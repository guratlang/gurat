// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "gurat/codegen/CodeGen.h"

#include "gurat/diagnostics/SetupError.h"
#include "gurat/ir/Ir.h"
#include "gurat/ir/Type.h"
#include "gurat/target/Target.h"

#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/SmallVector.h"
#include "llvm/ADT/StringRef.h"
#include "llvm/Analysis/CGSCCPassManager.h"
#include "llvm/Analysis/LoopAnalysisManager.h"
#include "llvm/IR/BasicBlock.h"
#include "llvm/IR/DerivedTypes.h"
#include "llvm/IR/Function.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/LLVMContext.h"
#include "llvm/IR/LegacyPassManager.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/PassManager.h"
#include "llvm/IR/Verifier.h"
#include "llvm/MC/TargetRegistry.h"
#include "llvm/Passes/OptimizationLevel.h"
#include "llvm/Passes/PassBuilder.h"
#include "llvm/Support/Casting.h"
#include "llvm/Support/CodeGen.h"
#include "llvm/Support/ErrorHandling.h"
#include "llvm/Support/FileSystem.h"
#include "llvm/Support/TargetSelect.h"
#include "llvm/Support/raw_ostream.h"
#include "llvm/Target/TargetMachine.h"
#include "llvm/Target/TargetOptions.h"
#include "llvm/TargetParser/Host.h"
#include "llvm/TargetParser/Triple.h"

#include <cstdint>
#include <expected>
#include <memory>
#include <optional>
#include <string>
#include <system_error>
#include <variant>
#include <vector>

using namespace gurat;

namespace {

// Make the LLVM description of the machine that runs gurat.
std::expected<std::unique_ptr<llvm::TargetMachine>, SetupError>
makeNativeMachine() {
  llvm::Triple HostTriple(llvm::sys::getDefaultTargetTriple());
  if (!HostTriple.isOSLinux() || !HostTriple.isX86_64())
    return std::unexpected(SetupError{
        .Message = "the target 'native' does not support this machine (" +
                   HostTriple.str() + ") yet",
        .Help = "use Linux on x86-64",
    });
  // The two functions give true when LLVM does not have the target.
  bool IsMissing = llvm::InitializeNativeTarget() ||
                   llvm::InitializeNativeTargetAsmPrinter();
  std::string LookupError;
  const llvm::Target *Target =
      llvm::TargetRegistry::lookupTarget(HostTriple, LookupError);
  if (IsMissing || Target == nullptr)
    return std::unexpected(SetupError{
        .Message = "LLVM cannot make programs for " + HostTriple.str(),
        .Help = "build gurat with an LLVM that supports x86-64",
    });
  // The CPU and the relocation model are the defaults of Clang, so that the
  // program runs on each x86-64 machine and links as a PIE.
  return std::unique_ptr<llvm::TargetMachine>(Target->createTargetMachine(
      HostTriple, /*CPU=*/"x86-64", /*Features=*/"", llvm::TargetOptions(),
      llvm::Reloc::PIC_, /*CM=*/std::nullopt, llvm::CodeGenOptLevel::Default));
}

// Make the LLVM description of a Cortex-M4 with FPU.
std::unique_ptr<llvm::TargetMachine> makeCortexM4Machine() {
  LLVMInitializeARMTargetInfo();
  LLVMInitializeARMTarget();
  LLVMInitializeARMTargetMC();
  LLVMInitializeARMAsmPrinter();
  llvm::Triple CortexMTriple(CortexM4Triple);
  std::string LookupError;
  const llvm::Target *Target =
      llvm::TargetRegistry::lookupTarget(CortexMTriple, LookupError);
  if (Target == nullptr)
    llvm_unreachable("the build links the LLVM code for Arm");
  // The program has a fixed address, the same as a C program from Clang.
  return std::unique_ptr<llvm::TargetMachine>(Target->createTargetMachine(
      CortexMTriple, /*CPU=*/"cortex-m4", /*Features=*/"",
      llvm::TargetOptions(), llvm::Reloc::Static, /*CM=*/std::nullopt,
      llvm::CodeGenOptLevel::Default));
}

std::expected<std::unique_ptr<llvm::TargetMachine>, SetupError>
makeTargetMachine(Target BuildTarget) {
  switch (BuildTarget) {
  case Target::Native:
    return makeNativeMachine();
  case Target::Mps2An386:
    return makeCortexM4Machine();
  }
  llvm_unreachable("unknown target");
}

llvm::Type *llvmType(Type T, llvm::LLVMContext &Context) {
  switch (T) {
  case Type::None:
    return llvm::Type::getVoidTy(Context);
  case Type::I32:
    return llvm::Type::getInt32Ty(Context);
  case Type::CStr:
    return llvm::PointerType::getUnqual(Context);
  case Type::StringLiteral:
    break;
  }
  llvm_unreachable("the IR does not have this type");
}

llvm::FunctionType *llvmFunctionType(const Signature &Type,
                                     llvm::LLVMContext &Context) {
  llvm::SmallVector<llvm::Type *, 4> Parameters;
  for (gurat::Type Parameter : Type.Parameters)
    Parameters.push_back(llvmType(Parameter, Context));
  return llvm::FunctionType::get(llvmType(Type.ReturnType, Context), Parameters,
                                 Type.IsVariadic);
}

// Makes the LLVM functions of one program.
class Generator {
public:
  Generator(const ir::Module &GuratProgram, llvm::Module &Module)
      : Program(&GuratProgram), Result(&Module) {}

  void generate() {
    // A function can call a function that comes after it, so all functions
    // must exist before the first body.
    for (const ir::Function &Function : Program->Functions)
      Functions.push_back(declareFunction(Function));
    for (const auto &[Function, Generated] :
         llvm::zip_equal(Program->Functions, Functions))
      for (const ir::Block &Block : Function.Blocks)
        generateBlock(Block,
                      *llvm::cast<llvm::Function>(Generated.getCallee()));
  }

private:
  llvm::FunctionCallee declareFunction(const ir::Function &Function);
  void generateBlock(const ir::Block &Block, llvm::Function &Generated);

  const ir::Module *Program;
  llvm::Module *Result;
  // In the order of Program.Functions.
  std::vector<llvm::FunctionCallee> Functions;
};

llvm::FunctionCallee Generator::declareFunction(const ir::Function &Function) {
  llvm::FunctionType *Type =
      llvmFunctionType(Function.Type, Result->getContext());
  // Two C functions can have the same name in the object file. Then LLVM gives
  // the same function for both.
  if (Function.Blocks.empty())
    return Result->getOrInsertFunction(Function.Name, Type);
  // The C start-up code calls only main. All other functions stay local, so
  // that their names cannot replace a function of the C library or the start-up
  // files. The '.' keeps their names different from the C names in this module.
  auto *Generated = llvm::Function::Create(
      Type,
      Function.IsMain ? llvm::GlobalValue::ExternalLinkage
                      : llvm::GlobalValue::InternalLinkage,
      Function.IsMain ? Function.Name : "gurat." + Function.Name, *Result);
  // Gurat has no exceptions.
  Generated->setDoesNotThrow();
  return Generated;
}

void Generator::generateBlock(const ir::Block &Block,
                              llvm::Function &Generated) {
  llvm::IRBuilder<> Builder(
      llvm::BasicBlock::Create(Result->getContext(), /*Name=*/"", &Generated));
  std::vector<llvm::Value *> CallResults;
  auto GenerateValue = [&](const ir::Value &Value) -> llvm::Value * {
    if (const auto *Number = std::get_if<std::int32_t>(&Value.Content))
      return Builder.getInt32(static_cast<std::uint32_t>(*Number));
    // LLVM adds the zero byte at the end of the string.
    if (const auto *Text = std::get_if<std::string>(&Value.Content))
      return Builder.CreateGlobalString(*Text);
    return CallResults[std::get<ir::CallResult>(Value.Content).Call];
  };
  for (const ir::Call &Call : Block.Calls) {
    llvm::SmallVector<llvm::Value *, 4> Arguments;
    for (const ir::Value &Argument : Call.Arguments)
      Arguments.push_back(GenerateValue(Argument));
    CallResults.push_back(
        Builder.CreateCall(Functions[Call.Callee], Arguments));
  }
  if (const auto &Value = Block.Terminator.Result)
    Builder.CreateRet(GenerateValue(*Value));
  else
    Builder.CreateRetVoid();
}

std::unique_ptr<llvm::Module> generateModule(const ir::Module &Program,
                                             const llvm::TargetMachine &Machine,
                                             llvm::LLVMContext &Context) {
  auto Result = std::make_unique<llvm::Module>("gurat", Context);
  Result->setTargetTriple(Machine.getTargetTriple());
  Result->setDataLayout(Machine.createDataLayout());
  if (Machine.isPositionIndependent()) {
    Result->setPICLevel(llvm::PICLevel::BigPIC);
    Result->setPIELevel(llvm::PIELevel::Large);
  }
  Generator(Program, *Result).generate();
  if (llvm::verifyModule(*Result, &llvm::errs()))
    llvm_unreachable("the LLVM IR is not correct");
  return Result;
}

// Run the LLVM passes of optimization level 2.
void optimize(llvm::Module &Module, llvm::TargetMachine &Machine) {
  llvm::LoopAnalysisManager LoopAnalyses;
  llvm::FunctionAnalysisManager FunctionAnalyses;
  llvm::CGSCCAnalysisManager CallGraphAnalyses;
  llvm::ModuleAnalysisManager ModuleAnalyses;
  llvm::PassBuilder Builder(&Machine);
  Builder.registerModuleAnalyses(ModuleAnalyses);
  Builder.registerCGSCCAnalyses(CallGraphAnalyses);
  Builder.registerFunctionAnalyses(FunctionAnalyses);
  Builder.registerLoopAnalyses(LoopAnalyses);
  Builder.crossRegisterProxies(LoopAnalyses, FunctionAnalyses,
                               CallGraphAnalyses, ModuleAnalyses);
  Builder.buildPerModuleDefaultPipeline(llvm::OptimizationLevel::O2)
      .run(Module, ModuleAnalyses);
}

} // namespace

std::expected<void, SetupError>
gurat::writeObjectFile(const ir::Module &Program, Target BuildTarget,
                       llvm::StringRef ObjectPath) {
  auto Machine = makeTargetMachine(BuildTarget);
  if (!Machine)
    return std::unexpected(Machine.error());
  llvm::LLVMContext Context;
  std::unique_ptr<llvm::Module> Module =
      generateModule(Program, **Machine, Context);
  optimize(*Module, **Machine);

  std::error_code EC;
  llvm::raw_fd_ostream OS(ObjectPath, EC, llvm::sys::fs::OF_None);
  if (!EC) {
    llvm::legacy::PassManager Passes;
    if ((*Machine)->addPassesToEmitFile(Passes, OS, /*DwoOut=*/nullptr,
                                        llvm::CodeGenFileType::ObjectFile))
      llvm_unreachable("LLVM can write object files for each target of gurat");
    Passes.run(*Module);
    OS.close();
    EC = OS.error();
    // The stream stops the program when nobody reads its error.
    OS.clear_error();
  }
  if (EC)
    return std::unexpected(SetupError{
        .Message = "cannot write '" + ObjectPath.str() + "': " + EC.message(),
        .Help = "",
    });
  return {};
}

std::expected<void, SetupError> gurat::dumpLlvmIr(llvm::raw_ostream &OS,
                                                  const ir::Module &Program,
                                                  Target BuildTarget) {
  auto Machine = makeTargetMachine(BuildTarget);
  if (!Machine)
    return std::unexpected(Machine.error());
  llvm::LLVMContext Context;
  generateModule(Program, **Machine, Context)->print(OS, /*AAW=*/nullptr);
  return {};
}
