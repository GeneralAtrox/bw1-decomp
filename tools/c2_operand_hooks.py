"""MSVC 6.5 operand log hooks. See docs/msvc6_operand_order.md for the field layout."""

from c2_patch import frame

STRINGS = {
    "line": "@L %x %x\\n",
    "base": "@B %x\\n",
    "fn": "@F %s\\n",
    "site": "@I %x %x %s\\n",
    "end": "@E\\n",
    "chunk": "@C %x %x\\n",
    "kind": "@K %x %x %x\\n",
    "slot": "@A %x %x\\n",
    "free": "@R %x\\n",
    "name": "@N %x %s\\n",
    "sort": "@S %x",
    "addr": " %x",
    "node": "@W %x %x %x %x %x %x",
    "child": " %x/%x/%x/%x/%x/%x/%x/%x",
    "nl": "\\n",
}


def log(fmt, *args):
    pushes = [f"push {a}" for a in reversed(args)]
    return "\n".join(pushes + [f"push_va {fmt}", "call logf", f"add esp, {4 * (len(args) + 1)}"])


def slot(reg):
    return log("slot", reg, f"dword ptr [{reg}+0x1c]")


# Trace the allocator itself, including calls outside symbol-record conversion.
# Every K is followed by its A, possibly with a new chunk in between.
HOOKS = [
    # c2 compresses file lines into a TU-wide index. Record a new range
    # (index, source line) and each function/inline's base index.
    (0x1071698D, "89480889480c", "mov [eax+8], ecx\n mov [eax+12], ecx",
     log("line", "ecx", "dword ptr [eax+0x10]")),
    (0x1071BB7D, "a35cc37a10", "mov [0x107ac35c], eax", log("base", "eax")),
    (0x1071B9D6, "89354cbc7910", "mov dword ptr [0x1079bc4c], esi",
     "mov eax, [0x107ac378]\n" + log("fn", "dword ptr [eax+0x18]")),
    (0x10718777, "8b57738bca", "mov edx, [edi+0x73]\n mov ecx, edx", f"""
      mov eax, [ebx+4]
      movzx eax, word ptr [eax+0x10]
      mov edx, {frame(0x1c)}
      add eax, [edx+0x24]
      mov ecx, {frame(0x34)}
      {log("site", "ecx", "eax", "dword ptr [edi+0x18]")}
    """),
    (0x107580FF, "8b463466893d60c37a10", "mov eax, [esi+0x34]\n mov word ptr [0x107ac360], di", log("end")),
    (0x107079EF, "8b154cbc7910", "mov edx, [0x1079bc4c]", log("chunk", "dword ptr [0x1079bc4c]", "eax")),
    (0x107017EB, "81e1ff000000", "and ecx, 255", f"""
      and ecx, 255
      mov eax, {frame(0)}
      {log("kind", "ecx", "eax", "dword ptr [0x107ac354]")}
    """),
    (0x1070180F, "8b4e288b561c", "mov ecx, [esi+0x28]\n mov edx, [esi+0x1c]", slot("esi")),
    (0x10701841, "8d4e54894804", "lea ecx, [esi+0x54]\n mov [eax+4], ecx", slot("esi")),
    (0x10701873, "8b0d80bc7910", "mov ecx, [0x1079bc80]", slot("esi")),
    (0x1070188C, "8b5628b915000000", "mov edx, [esi+0x28]\n mov ecx, 21", slot("esi")),
    (0x107018D4, "8b0d48bc7910", "mov ecx, [0x1079bc48]", slot("esi")),
    (0x10701910, "8d5654895004", "lea edx, [esi+0x54]\n mov [eax+4], edx", slot("esi")),
    (0x10701922, "a374bc7910", "mov [0x1079bc74], eax", slot("esi")),
    # Log inside the loops, since a single release can free a chain.
    (0x1070625A, "8b460c894e28", "mov eax, [esi+12]\n mov [esi+0x28], ecx", log("free", "esi")),
    (0x10706279, "8b561c8b0d80bc7910", "mov edx, [esi+0x1c]\n mov ecx, [0x1079bc80]", log("free", "esi")),
    (0x1071DB70, "8bf08a4704", "mov esi, eax\n mov al, [edi+4]", f"""
      cmp byte ptr [edi+4], 1
      jne 1f
      cmp dword ptr [edi+0x18], 0
      je 1f
      {log("name", "eax", "dword ptr [edi+0x18]")}
    1:
    """),
]

# Save the list before each sort. Read back the sorted list and the weight
# c2 actually stored at both exits, including noncommutative definitions.
for at, reg, code in [(0x1070D8F7, "ebp", "8b4d18"), (0x1070DA85, "ebx", "8b4b18"),
                      (0x1070D8E2, "esi", "8b4e18")]:
    HOOKS.append((at, code + "baaef67010", f"mov ecx, [{reg}+0x18]\n mov edx, 0x1070f6ae", f"""
      mov edi, [{reg}+0x18]
      {log("sort", reg)}
    1:
      test edi, edi
      jz 2f
      {log("addr", "edi")}
      mov edi, [edi]
      jmp 1b
    2:
      {log("nl")}
    """))

for at, reg, code, displaced in [
    (0x1070D86F, "ebp", "0bf089750c", "or esi, eax\n mov [ebp+12], esi"),
    (0x1070D997, "ebx", "0bf089730c", "or esi, eax\n mov [ebx+12], esi"),
]:
    HOOKS.append((at, code, displaced, f"""
      or esi, eax
      mov edi, {reg}
      movzx eax, byte ptr [edi+8]
      movzx ebx, word ptr [edi+10]
      shl ebx, 8
      or eax, ebx
      or eax, {0x1000000 if reg == "ebx" else 0}
      movzx edx, word ptr [edi+0x10]
      mov ecx, [edi+0x1c]
      test ecx, ecx
      jz 1f
      mov ecx, [ecx+0x14]
    1:
      {log("node", "edi", "dword ptr [edi+4]", "eax", "esi", "edx", "ecx")}
      mov edi, [edi+0x18]
    2:
      test edi, edi
      jz 6f
      movzx ebx, byte ptr [edi+8]
      xor edx, edx
      xor esi, esi
      xor ebp, ebp
      mov eax, edi
      cmp ebx, 5
      je 3f
      cmp ebx, 6
      jne 4f
    3:
      mov esi, [edi+0x24]
      mov eax, [edi+0x28]
      test eax, eax
      jz 5f
    4:
      movzx ebp, byte ptr [eax+8]
      cmp ebp, 1
      jb 5f
      cmp ebp, 3
      ja 5f
      mov edx, [eax+0x14]
    5:
      xor ecx, ecx
      test edx, edx
      jz 7f
      movzx eax, byte ptr [edx+4]
      shl eax, 8
      or ebx, eax
      cmp ebp, 3
      je 7f
      mov ecx, [edx+0x14]
    7:
      {log("child", "edi", "dword ptr [edi+4]", "ebx", "dword ptr [edi+12]", "edx", "ecx", "esi", "ebp")}
      mov edi, [edi]
      jmp 2b
    6:
      {log("nl")}
    """))
