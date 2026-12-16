// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

#include "gurat/codegen/CodeGen.h"

#include "gurat/diagnostics/SetupError.h"
#include "gurat/ir/Ir.h"
#include "gurat/ir/Type.h"

#include "llvm/ADT/StringRef.h"
#include "llvm/Analysis/CGSCCPassManager.h"
#include "llvm/Analysis/LoopAnalysisManager.h"
#include "llvm/IR/BasicBlock.h"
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

using namespace gurat;

namespace {

// Make the LLVM description of the machine that runs gurat.
std::expected<std::unique_ptr<llvm::TargetMachine>, SetupError>
makeTargetMachine() {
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

llvm::Type *llvmType(Type T, llvm::LLVMContext &Context) {
  switch (T) {
  case Type::None:
    return llvm::Type::getVoidTy(Context);
  case Type::I32:
    return llvm::Type::getInt32Ty(Context);
  }
  llvm_unreachable("unknown type");
}

void generateFunction(const ir::Function &Function, llvm::Module &Result) {
  llvm::LLVMContext &Context = Result.getContext();
  auto *Type = llvm::FunctionType::get(llvmType(Function.ReturnType, Context),
                                       /*isVarArg=*/false);
  // The C start-up code calls only the entry function. All other functions stay
  // local, so that their names cannot replace a function of the C library or
  // the start-up files.
  auto Linkage = Function.IsEntry ? llvm::GlobalValue::ExternalLinkage
                                  : llvm::GlobalValue::InternalLinkage;
  auto *Generated =
      llvm::Function::Create(Type, Linkage, Function.Name, Result);
  // Gurat has no exceptions.
  Generated->setDoesNotThrow();
  for (const ir::Block &Block : Function.Blocks) {
    llvm::IRBuilder<> Builder(
        llvm::BasicBlock::Create(Context, /*Name=*/"", Generated));
    if (const auto &Value = Block.Terminator.Value)
      Builder.CreateRet(
          Builder.getInt32(static_cast<std::uint32_t>(Value->Value)));
    else
      Builder.CreateRetVoid();
  }
}

std::unique_ptr<llvm::Module> generateModule(const ir::Module &Program,
                                             const llvm::TargetMachine &Machine,
                                             llvm::LLVMContext &Context) {
  auto Result = std::make_unique<llvm::Module>("gurat", Context);
  Result->setTargetTriple(Machine.getTargetTriple());
  Result->setDataLayout(Machine.createDataLayout());
  Result->setPICLevel(llvm::PICLevel::BigPIC);
  Result->setPIELevel(llvm::PIELevel::Large);
  for (const ir::Function &Function : Program.Functions)
    generateFunction(Function, *Result);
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
gurat::writeObjectFile(const ir::Module &Program, llvm::StringRef ObjectPath) {
  auto Machine = makeTargetMachine();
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
      llvm_unreachable("x86-64 can always write object files");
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
                                                  const ir::Module &Program) {
  auto Machine = makeTargetMachine();
  if (!Machine)
    return std::unexpected(Machine.error());
  llvm::LLVMContext Context;
  generateModule(Program, **Machine, Context)->print(OS, /*AAW=*/nullptr);
  return {};
}
