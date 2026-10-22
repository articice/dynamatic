//===- HWCollapseWireUnits.cpp - Remove pure-wiring unit instances -*- C++ -*-===//
//
// Dynamatic is under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//
//
// Implements the --hw-collapse-wire-units pass. Some RTL units are only wires
// between their channels (e.g., handshake.store forwards address and data to
// the memory interface unchanged). Their instances are replaced by the wiring
// itself: every user of a forwarded output uses the matching input instead.
// Their external modules are erased once no instance is left.
//
//===----------------------------------------------------------------------===//

#include "dynamatic/Dialect/HW/HWOps.h"
#include "dynamatic/Support/Utils/Utils.h"
#include "dynamatic/Transforms/Passes.h"
#include "mlir/IR/SymbolTable.h"
#include "llvm/ADT/StringMap.h"

#define DEBUG_TYPE "hw-collapse-wire-units"

namespace dynamatic {
#define GEN_PASS_DEF_COLLAPSEWIREUNITS
#include "dynamatic/Transforms/Passes.h.inc"
} // namespace dynamatic

using namespace mlir;
using namespace dynamatic;

namespace {

/// Output port -> the input port it is wired to.
using Wiring = SmallVector<std::pair<StringRef, StringRef>>;

/// RTL units (hw.name) that are only wires, with the wiring of every output.
/// It must match the units' RTL (data/verilog, data/vhdl): each output is
/// exactly one input of the same type.
const llvm::StringMap<Wiring> &wireUnits() {
  static const llvm::StringMap<Wiring> units = {
      {"handshake.store", {{"addrOut", "addrIn"}, {"dataToMem", "dataIn"}}},
      {"handshake.br", {{"outs", "ins"}}},
  };
  return units;
}

struct CollapseWireUnitsPass
    : public dynamatic::impl::CollapseWireUnitsBase<CollapseWireUnitsPass> {
  using Base::Base;
  void runOnOperation() override;
};

} // namespace

/// Index of the port with the given name, or -1.
static int portIndex(ArrayRef<StringAttr> names, StringRef name) {
  for (auto [i, n] : llvm::enumerate(names))
    if (n.getValue() == name)
      return i;
  return -1;
}

void CollapseWireUnitsPass::runOnOperation() {
  ModuleOp top = getOperation();
  SmallVector<hw::InstanceOp> collapsed;
  llvm::StringMap<unsigned> counts;

  WalkResult walk = top.walk([&](hw::InstanceOp inst) -> WalkResult {
    auto ext = dyn_cast_or_null<hw::HWModuleExternOp>(
        SymbolTable::lookupNearestSymbolFrom(inst, inst.getModuleNameAttr()));
    if (!ext)
      return WalkResult::advance();
    auto rtlName = ext->getAttrOfType<StringAttr>(RTL_NAME_ATTR_NAME);
    if (!rtlName)
      return WalkResult::advance();
    auto unit = wireUnits().find(rtlName.getValue());
    if (unit == wireUnits().end())
      return WalkResult::advance();

    SmallVector<StringAttr> ins = ext.getInputNamesStr();
    SmallVector<StringAttr> outs = ext.getOutputNamesStr();
    if (unit->second.size() != outs.size()) {
      inst.emitError() << rtlName.getValue() << " has " << outs.size()
                       << " outputs, but its wiring lists "
                       << unit->second.size();
      return WalkResult::interrupt();
    }
    for (auto [out, in] : unit->second) {
      int o = portIndex(outs, out), i = portIndex(ins, in);
      if (o < 0 || i < 0) {
        inst.emitError() << rtlName.getValue() << ": no port " << out
                         << " or " << in;
        return WalkResult::interrupt();
      }
      Value from = inst.getOperand(i);
      Value to = inst.getResult(o);
      if (from.getType() != to.getType()) {
        inst.emitError() << rtlName.getValue() << ": " << in << " and " << out
                         << " have different types";
        return WalkResult::interrupt();
      }
      to.replaceAllUsesWith(from);
    }
    collapsed.push_back(inst);
    ++counts[rtlName.getValue()];
    return WalkResult::advance();
  });
  if (walk.wasInterrupted())
    return signalPassFailure();

  for (hw::InstanceOp inst : collapsed)
    inst.erase();

  // External modules of wire units that are no longer instantiated
  SymbolTable symbols(top);
  for (hw::HWModuleExternOp ext :
       llvm::make_early_inc_range(top.getOps<hw::HWModuleExternOp>())) {
    auto rtlName = ext->getAttrOfType<StringAttr>(RTL_NAME_ATTR_NAME);
    if (rtlName && wireUnits().count(rtlName.getValue()) &&
        SymbolTable::symbolKnownUseEmpty(ext, top))
      symbols.erase(ext);
  }

  LLVM_DEBUG({
    for (auto &c : counts)
      llvm::dbgs() << "collapsed " << c.getValue() << " " << c.getKey()
                   << "\n";
  });
}
