"""Track byte ranges in straight-line x86 code for the operand logger."""

import re
from collections import Counter
from dataclasses import dataclass


@dataclass(frozen=True)
class Value:
    text: str
    source: str = ""
    stores: tuple = ()

    def describe(self):
        if not self.stores:
            return self.text
        path = " -> ".join(f"+{at:#x}" for at in self.stores)
        return f"{self.text} ({self.source} via {path})"


class Stack:
    """A slot denotes a value only between a defining store and the next
    overlapping write. Keep copies alive independently of the source slot.
    """

    def __init__(self, refs):
        self.refs = refs
        self.counts = Counter()
        self.clear()

    def clear(self):
        self.address_taken = False
        self.sp = 0
        self.slots = {}
        self.regs = {}

    def result(self, name):
        self.counts[name] += 1
        return Value(name, f"{name}#{self.counts[name]}")

    def location(self, ins, operand):
        mem = operand.mem
        base = ins.reg_name(mem.base)
        if mem.index or base not in ("esp", "ebp"):
            return None
        start = mem.disp + (self.sp if base == "esp" else 0)
        return base, start, start + operand.size

    def read(self, ins, operand, text):
        place = self.location(ins, operand)
        if place in self.slots:
            v = self.slots[place]
            return Value(text, v.source, v.stores)
        ref = self.refs.get(ins.address + ins.disp_offset)
        return Value(text, f"[{ref}]" if ref and not operand.mem.base and not operand.mem.index else "")

    def write(self, place, addr, value=None):
        if not place:
            return
        base, lo, hi = place
        for key in list(self.slots):
            if key[0] == base and key[1] < hi and key[2] > lo:
                del self.slots[key]
        if value and value.source:
            self.slots[place] = Value("", value.source, value.stores + (addr,))

    def integer(self, ins, cs):
        op, args = ins.mnemonic, ins.operands
        if op == "lea" and self.location(ins, args[1]):
            self.address_taken = True
        if op == "call" and not self.address_taken:
            # A direct __cdecl scalar helper leaves argument cleanup to
            # the caller. No local address was formed in this block.
            callee = self.refs.get(ins.address + ins.imm_offset, "")
            if re.fullmatch(r"\?.+@@YA[HIMN][HIMN]+@Z", callee):
                self.regs.clear()
                return
        if op.startswith(("call", "j", "loop", "ret")):
            self.clear()
            return
        value = None
        if op == "mov":
            src = args[1]
            if src.type == cs.CS_OP_MEM:
                value = self.read(ins, src, "")
            elif src.type == cs.CS_OP_REG:
                value = self.regs.get(src.reg)
            elif src.type == cs.CS_OP_IMM:
                value = Value("", f"{src.imm:#x}")
        for operand in args:
            if operand.type == cs.CS_OP_MEM and operand.access & cs.CS_AC_WRITE:
                self.write(self.location(ins, operand), ins.address, value)
        for reg in ins.regs_access()[1]:
            self.regs.pop(reg, None)
            name = ins.reg_name(reg)
            if name == "esp":
                if op == "push" and args:
                    self.sp -= args[0].size
                    self.write(("esp", self.sp, self.sp + args[0].size), ins.address)
                elif op == "pop" and args:
                    self.write(("esp", self.sp, self.sp + args[0].size), ins.address)
                    self.sp += args[0].size
                elif op in ("add", "sub") and args[1].type == cs.CS_OP_IMM:
                    delta = args[1].imm * (1 if op == "add" else -1)
                    if delta > 0:
                        self.write(("esp", self.sp, self.sp + delta), ins.address)
                    self.sp += delta
                else:
                    self.clear()
            elif name == "ebp":
                self.slots = {k: v for k, v in self.slots.items() if k[0] != "ebp"}
            elif len(name) == 2:
                self.regs.clear()
        if value and args[0].type == cs.CS_OP_REG:
            self.regs[args[0].reg] = value
