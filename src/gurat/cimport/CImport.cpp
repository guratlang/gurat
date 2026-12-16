// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "gurat/cimport/CImport.h"

#include "gurat/ir/Type.h"
#include "gurat/target/Target.h"

// NOLINTNEXTLINE(llvm-include-order): clang-format sorts Clang before LLVM
#include "clang/AST/ASTConsumer.h"
#include "clang/AST/ASTContext.h"
#include "clang/AST/Decl.h"
#include "clang/AST/DeclBase.h"
#include "clang/AST/Mangle.h"
#include "clang/AST/Type.h"
#include "clang/Basic/Diagnostic.h"
#include "clang/Basic/DiagnosticLex.h"
#include "clang/Basic/DiagnosticOptions.h"
#include "clang/Basic/SourceManager.h"
#include "clang/Basic/Specifiers.h"
#include "clang/Driver/CreateInvocationFromArgs.h"
#include "clang/Frontend/CompilerInstance.h"
#include "clang/Frontend/CompilerInvocation.h"
#include "clang/Frontend/FrontendAction.h"
#include "clang/Lex/MacroInfo.h"
#include "clang/Lex/Preprocessor.h"
#include "clang/Lex/PreprocessorOptions.h"
#include "llvm/ADT/SmallString.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/Support/Casting.h"
#include "llvm/Support/MemoryBuffer.h"
#include "llvm/Support/VirtualFileSystem.h"

#include <expected>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace gurat;

namespace {

// Clang reads this file from memory. It only includes the header.
constexpr llvm::StringLiteral MainFileName = "gurat-import.c";

constexpr llvm::StringLiteral OnlyFunctionsHelp =
    "this version of Gurat can import only C functions";

// The Gurat type of a C type, or no value when this version has none. Only a
// result can have the type `void`.
std::optional<Type> importType(clang::QualType CType) {
  if (CType->isVoidType())
    return Type::None;
  if (CType->isSpecificBuiltinType(clang::BuiltinType::Int))
    return Type::I32;
  if (!CType->isPointerType())
    return std::nullopt;
  clang::QualType Pointee = CType->getPointeeType();
  // `char` has a sign on x86-64, but not on Arm.
  bool IsChar = Pointee->isSpecificBuiltinType(clang::BuiltinType::Char_S) ||
                Pointee->isSpecificBuiltinType(clang::BuiltinType::Char_U);
  if (IsChar && !Pointee.isVolatileQualified())
    return Type::CStr;
  return std::nullopt;
}

// The signature of a C function, or the help text when this version cannot
// import it.
std::expected<Signature, std::string>
importSignature(const clang::FunctionDecl &Function) {
  if (Function.isDefined())
    return std::unexpected("its code is in the header: this version of Gurat "
                           "can call only functions of a C library");
  if (Function.getStorageClass() == clang::SC_Static)
    return std::unexpected("it is `static` in the header: this version of "
                           "Gurat can call only functions of a C library");
  const auto *CType = Function.getType()->getAs<clang::FunctionProtoType>();
  if (CType == nullptr)
    return std::unexpected("the header does not give the types of its "
                           "parameters: write `(void)` in the header for a "
                           "function with no parameters");
  if (CType->getCallConv() != clang::CC_C)
    return std::unexpected("it does not use the normal calling convention of "
                           "this machine");

  auto TypeHelp = [&](clang::QualType Unsupported) {
    return "it uses the type `" +
           Unsupported.getUnqualifiedType().getAsString(
               Function.getASTContext().getPrintingPolicy()) +
           "`: this version of Gurat can import only functions with the C "
           "types `int`, `char *` and `const char *`";
  };
  std::optional<Type> ReturnType = importType(CType->getReturnType());
  if (!ReturnType)
    return std::unexpected(TypeHelp(CType->getReturnType()));
  Signature Result = {
      .Parameters = {},
      .ReturnType = *ReturnType,
      .IsVariadic = CType->isVariadic(),
  };
  for (clang::QualType Parameter : CType->param_types()) {
    std::optional<Type> ParameterType = importType(Parameter);
    if (!ParameterType)
      return std::unexpected(TypeHelp(Parameter));
    Result.Parameters.push_back(*ParameterType);
  }
  return Result;
}

// The kind of a C declaration that is not a function, for an error message.
llvm::StringRef describeKind(const clang::NamedDecl &Declaration) {
  if (const auto *Tag = llvm::dyn_cast<clang::TagDecl>(&Declaration))
    return Tag->getKindName();
  if (llvm::isa<clang::EnumConstantDecl>(Declaration))
    return "enum constant";
  if (llvm::isa<clang::TypedefNameDecl>(Declaration))
    return "type";
  return "variable";
}

// Copies the declarations from the Clang syntax tree.
class DeclarationReader : public clang::ASTConsumer {
public:
  DeclarationReader(CHeader &Header, clang::Preprocessor &Preprocessor)
      : Result(&Header), Macros(&Preprocessor) {}

  void HandleTranslationUnit(clang::ASTContext &Context) override {
    clang::ASTNameGenerator SymbolNames(Context);
    readDeclarations(*Context.getTranslationUnitDecl(), SymbolNames);
    readMacros(Context.getSourceManager());
    // In C, a struct can have the same name as a function or a variable. Then
    // the name alone is not the struct.
    for (const clang::TagDecl *Tag : Tags)
      addUnsupportedName(Tag->getName(), describeKind(*Tag), OnlyFunctionsHelp);
  }

private:
  void readDeclarations(const clang::DeclContext &Declarations,
                        clang::ASTNameGenerator &SymbolNames) {
    for (const clang::Decl *Declaration : Declarations.decls()) {
      // Clang adds some types that are not in the header.
      if (Declaration->isImplicit())
        continue;
      if (const auto *Tag = llvm::dyn_cast<clang::TagDecl>(Declaration)) {
        Tags.push_back(Tag);
        // The names in a struct or an enum are also names of the file.
        readDeclarations(*Tag, SymbolNames);
      } else if (const auto *Function =
                     llvm::dyn_cast<clang::FunctionDecl>(Declaration)) {
        readFunction(*Function->getMostRecentDecl(), SymbolNames);
      } else if (const auto *Named =
                     llvm::dyn_cast<clang::NamedDecl>(Declaration);
                 Named != nullptr && !llvm::isa<clang::FieldDecl>(Named)) {
        addUnsupportedName(Named->getName(), describeKind(*Named),
                           OnlyFunctionsHelp);
      }
    }
  }

  void readFunction(const clang::FunctionDecl &Function,
                    clang::ASTNameGenerator &SymbolNames) {
    std::string Symbol = SymbolNames.getName(&Function);
    auto Type = importSignature(Function);
    if (!Type)
      addUnsupportedName(Function.getName(), "function", Type.error());
    else if (llvm::StringRef(Symbol).starts_with("llvm."))
      addUnsupportedName(Function.getName(), "function",
                         "its name in the object file is `" + Symbol +
                             "`, and LLVM uses such names for its own "
                             "functions");
    else
      Result->Functions.try_emplace(Function.getName(),
                                    CFunction{
                                        .Symbol = std::move(Symbol),
                                        .Type = std::move(*Type),
                                    });
  }

  void readMacros(const clang::SourceManager &Sources) {
    for (const auto &Macro : Macros->macros()) {
      // The last `#define` or `#undef` of the macro.
      const clang::MacroDirective *Directive = Macro.second.getLatest();
      if (Directive == nullptr || !Directive->isDefined())
        continue;
      const clang::MacroInfo *Info = Directive->getMacroInfo();
      // Clang itself defines macros such as `linux`.
      if (Info != nullptr && !Info->isBuiltinMacro() &&
          !Sources.isWrittenInBuiltinFile(Info->getDefinitionLoc()))
        addUnsupportedName(Macro.first->getName(), "macro", OnlyFunctionsHelp);
    }
  }

  // The first declaration of a name that is not a function wins.
  void addUnsupportedName(llvm::StringRef Name, llvm::StringRef Kind,
                          llvm::StringRef Help) {
    Result->UnsupportedNames.try_emplace(
        Name, UnsupportedCName{.Kind = Kind.str(), .Help = Help.str()});
  }

  CHeader *Result;
  clang::Preprocessor *Macros;
  std::vector<const clang::TagDecl *> Tags;
};

class ReadHeaderAction : public clang::ASTFrontendAction {
public:
  explicit ReadHeaderAction(CHeader &Header) : Result(&Header) {}

protected:
  std::unique_ptr<clang::ASTConsumer>
  CreateASTConsumer(clang::CompilerInstance &Compiler,
                    llvm::StringRef /*FileName*/) override {
    return std::make_unique<DeclarationReader>(*Result,
                                               Compiler.getPreprocessor());
  }

private:
  CHeader *Result;
};

// Keeps the first error and ignores all other messages.
class FirstError : public clang::DiagnosticConsumer {
public:
  void HandleDiagnostic(clang::DiagnosticsEngine::Level Level,
                        const clang::Diagnostic &Info) override {
    clang::DiagnosticConsumer::HandleDiagnostic(Level, Info);
    if (Level < clang::DiagnosticsEngine::Error || First)
      return;
    First = CHeaderError();
    // Clang finds some errors of the header only after its end. Then the
    // position is in the main file, which the user does not know.
    bool IsInMainFile =
        Info.hasSourceManager() &&
        Info.getSourceManager().isInMainFile(Info.getLocation());
    First->IsNotFound =
        IsInMainFile && Info.getID() == clang::diag::err_pp_file_not_found;
    if (Info.hasSourceManager() && !IsInMainFile)
      First->Message =
          Info.getLocation().printToString(Info.getSourceManager()) + ": ";
    llvm::SmallString<128> Text;
    Info.FormatDiagnostic(Text);
    First->Message += Text;
  }

  // The first error, or no value when there was none.
  [[nodiscard]] const std::optional<CHeaderError> &get() const { return First; }

private:
  std::optional<CHeaderError> First;
};

// The command line that reads MainFileName for a target.
std::vector<std::string> makeClangArguments(Target BuildTarget) {
  // The Clang driver knows where each Linux distribution has the C headers.
  if (BuildTarget == Target::Native)
    return {GURAT_CLANG_PATH, MainFileName.str()};
  // The board has its own C headers, so Clang must not look at the headers of
  // this machine.
  const std::string IncludeFolder = GURAT_CORTEX_M_LIBS "/include";
  return {
      GURAT_CLANG_PATH,
      ("--target=" + CortexM4Triple).str(),
      ("-mcpu=" + CortexM4Cpu).str(),
      "-nostdlibinc",
      "-isystem",
      IncludeFolder,
      MainFileName.str(),
  };
}

} // namespace

std::expected<CHeader, CHeaderError> gurat::readCHeader(llvm::StringRef Header,
                                                        Target BuildTarget) {
  FirstError Errors;
  clang::CreateInvocationOptions Options;
  clang::DiagnosticOptions DiagnosticOptions;
  Options.Diags = clang::CompilerInstance::createDiagnostics(
      *llvm::vfs::getRealFileSystem(), DiagnosticOptions, &Errors,
      /*ShouldOwnClient=*/false);
  std::vector<std::string> Arguments = makeClangArguments(BuildTarget);
  std::vector<const char *> ArgumentPointers;
  ArgumentPointers.reserve(Arguments.size());
  for (const std::string &Argument : Arguments)
    ArgumentPointers.push_back(Argument.c_str());
  std::shared_ptr<clang::CompilerInvocation> Invocation =
      clang::createInvocation(ArgumentPointers, std::move(Options));
  CHeader Result;
  if (Invocation) {
    // Without carets, Clang does not write the number of errors to stderr.
    Invocation->getDiagnosticOpts().ShowCarets = false;
    std::string MainFile = ("#include <" + Header + ">\n").str();
    Invocation->getPreprocessorOpts().addRemappedFile(
        MainFileName, llvm::MemoryBuffer::getMemBufferCopy(MainFile).release());
    clang::CompilerInstance Compiler(std::move(Invocation));
    Compiler.createVirtualFileSystem();
    Compiler.createDiagnostics(&Errors, /*ShouldOwnClient=*/false);
    ReadHeaderAction Action(Result);
    // When this fails, Errors has the reason.
    Compiler.ExecuteAction(Action);
  }
  if (Errors.get())
    return std::unexpected(*Errors.get());
  return Result;
}
