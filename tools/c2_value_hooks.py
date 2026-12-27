"""Decision sites in the 12.00.8966 copy propagation and frame walks."""

from c2_operand_hooks import HOOKS as OPERAND_HOOKS, STRINGS as OPERAND_STRINGS, log
from c2_patch import frame


def instrumentation():
    # Keep the same function boundaries, compressed line numbers and names
    # as c2-operand-log. Descriptor addresses are local to this compile.
    common = {0x1071698D, 0x1071BB7D, 0x1071B9D6, 0x1071DB70}
    hooks = [hook for hook in OPERAND_HOOKS if hook[0] in common]
    strings = {key: OPERAND_STRINGS[key] for key in ("line", "base", "fn", "name")}

    def event(at, original, displaced, tag, fields="", setup=""):
        args = fields.split()
        fmt = f"fmt{at:x}"
        strings[fmt] = "@" + tag + " %x" * len(args) + r"\n"
        pushes = ["dword ptr " + s if s.startswith("[") else s for s in args]
        hooks.append((at, original, displaced, setup + "\n" + log(fmt, *pushes) + "\n9:"))

    # Snapshot aggregate locals after inlining. Same 0x54-byte descriptor
    # arena walk as 10733de0. Only take roots, never field views.
    strings["local"] = r"@LOCAL %x %x %x\n"
    hooks.append((0x1075817A, "e89ba9fbff", "call_va 0x10712b1a", f"""
        mov esi, [0x1079bc50]
      1:
        test esi, esi
        jz 5f
        lea edi, [esi+12]
      2:
        cmp edi, [esi+4]
        jae 4f
        cmp byte ptr [edi+4], 4
        jne 3f
        cmp [edi+8], edi
        jne 3f
        movzx eax, word ptr [edi+0x10]
        and eax, 0xf000
        cmp eax, 0x5000
        jne 3f
        {log("local", "edi", "dword ptr [edi+0x1c]", "dword ptr [edi+0x20]")}
      3:
        add edi, 0x54
        jmp 2b
      4:
        mov esi, [esi]
        jmp 1b
      5:
    """))

    # 10709b5a has one caller. Capture a lookup (including early exits),
    # every fully covering candidate, the one available and the return.
    event(0x10709B7E, "85ed744c8bce",
          "test ebp, ebp; jnz 1f; jmp_va 0x10709bce; 1: mov ecx, esi", "USE",
          "[edi+0x10] [edi+4] [esi+8] [ebp+0x1c] [ebp+8] [ebp+0x24] [ebp+0x20]",
          "test ebp, ebp; jz 9f")
    event(0x10709B89, "85c07541f6460908",
          "test eax, eax; jz 1f; jmp_va 0x10709bce; 1: test byte ptr [esi+9], 8",
          "GUARD", "eax [edi+0x10]")
    event(0x10709B99, "8b5d0885db", "mov ebx, [ebp+8]; test ebx, ebx", "SCAN")
    event(0x10709BE2, "8b7e048b4714", "mov edi, [esi+4]; mov eax, [edi+0x14]", "C",
          "[ebx+0x1c] [ebx+0x24] [ebx+0x20] [eax+0x1c] [eax+0x14]", "mov eax, [esi+4]")
    event(0x10709C06, "8b7f188b570c", "mov edi, [edi+0x18]; mov edx, [edi+12]", "AVAILABLE",
          "[edi+0x1c] [ecx+8] eax ebx edx", """
        mov ecx, [edi+0x18]
        mov ecx, [ecx+12]
        mov ecx, [ecx]
        xor eax, eax
        xor ebx, ebx
        xor edx, edx
        cmp byte ptr [ecx+8], 1
        jb 1f
        cmp byte ptr [ecx+8], 2
        ja 1f
        mov eax, [ecx+0x14]
        mov ebx, [eax+8]
        mov edx, [eax+0x24]
        mov eax, [eax+0x1c]
      1:
    """)
    event(0x10709C19, "a100f17910", "mov eax, [0x1079f100]", "SAFE")
    event(0x10709D21, "8b7424108bce", "mov esi, [esp+16]; mov ecx, esi", "RESTRICT")
    event(0x10709C46, "8b5c2414be5b010000", "mov ebx, [esp+20]; mov esi, 0x15b", "COPY")
    event(0x10709F6B, "807d04070f848dfeffff",
          "cmp byte ptr [ebp+4], 7; jne 1f; jmp_va 0x10709e02; 1:", "K7", "[ebp+4]")
    event(0x10709C78, "a118f17910", "mov eax, [0x1079f118]", "K3", "[edx+0x30]")
    event(0x10709DB1, "8b4b1c8bd7", "mov ecx, [ebx+0x1c]; mov edx, edi", "AGG")
    event(0x10709F2D, "668b470a8bc8", "mov ax, [edi+10]; mov ecx, eax", "INDIRECT")
    event(0x10709E17, "8b4c2410f6411020", "mov ecx, [esp+16]; test byte ptr [ecx+16], 0x20", "COMPAT")
    event(0x10709CC7, "817b047d010000", "cmp dword ptr [ebx+4], 0x17d", "TEMP", "[ebx+4]")
    event(0x10709F7A, "8bc8bb01000000", "mov ecx, eax; mov ebx, 1", "TYPE", "eax esi")
    event(0x10709E3D, "a12cc17a10", "mov eax, [0x107ac12c]", "ACCEPT")
    event(0x10709EAB, "894614f6c206", "mov [esi+0x14], eax; test dl, 6", "VIEW",
          "[eax+0x1c] [eax+8] [eax+0x24]")
    event(0x1070990B, "8bf085f6751a",
          "mov esi, eax; test esi, esi; jz 1f; jmp_va 0x1070992b; 1:", "R", "eax")

    event(0x10708F59, "8b4f54890db8e17a10",
          "mov ecx, [edi+0x54]; mov [0x107ae1b8], ecx", "BLOCK")

    # A write invalidates overlapping views. Record the set passed to
    # 10750fe8 or 1070a3ea, alongside the affected descriptor range.
    for site, code, target, offset in (
        (0x1070A276, "e86d6d0400", "0x10750fe8", "0x44"),
        (0x1070A453, "e892ffffff", "0x1070a3ea", "0x40"),
    ):
        event(site, code, "call_va " + target, "OVERLAP",
              "[edi+8] [edi+0x24] [edi+0x20] [esi+0x1c] [esi+0x24] [esi+0x20] eax",
              f"mov eax, [esi+{offset}]")

    # The two recursive invalidators subtract blocks of 32 bits. Keep
    # only bits actually cleared in the current availability set.
    event(0x107024EB, "894e0885c0", "mov [esi+8], ecx; test eax, eax",
          "KILL", "[esi] edx eax", f"""
        cmp ebx, [0x107ae1b8]
        jne 9f
        mov eax, {frame(12)}
        mov edx, [esi+8]
        xor edx, ecx
        jz 9f
    """)

    # Frame usage, two interference probes and the final group and offset.
    for at, tag in ((0x10733ED5, "READ"), (0x10733F77, "WRITE")):
        event(at, "ba01000000", "mov edx, 1", tag, "ecx [ebx+0x10] [ebx+4]")
    event(0x10733FCC, "a118f27910", "mov eax, [0x1079f218]", "HOME",
          "esi [esi+0x1c] [esi+0x20] [esi+0x34] [esi+0x10]")
    event(0x1074B8AB, "8b3520f27910", "mov esi, [0x1079f220]", "RESET")
    event(0x1074BBAA, "8b5428088b4c2414", "mov edx, [eax+ebp+8]; mov ecx, [esp+0x14]",
          "TRY", "ebx esi [eax+ebp+8]")
    event(0x1074BB22, "a104f27910", "mov eax, [0x1079f204]", "SECOND", "ebx esi")
    # At the successful exit of the set intersection, find one
    # conflicting member through the table filled at 10733fd1.
    event(0x107254D3, "5f5eb801000000", "pop edi; pop esi; mov eax, 1",
          "CONFLICT", "[edx+0x1c]", f"""
        cmp dword ptr {frame(12)}, 0x1074bb38
        jne 9f
        and esi, [eax+8]
        bsf esi, esi
        add esi, ecx
        mov edx, [0x1079f218]
        mov edx, [edx+esi*4]
    """)
    event(0x1074B7CA, "a128f27910", "mov eax, [0x1079f228]", "GROUP", "ecx edi",
          "mov ecx, " + frame(0x14))
    event(0x1074BB40, "a128f27910", "mov eax, [0x1079f228]", "GROUP", "ebx esi")
    event(0x1074BC2A, "a124f27910", "mov eax, [0x1079f224]", "GROUP", "ebx [0x1079f224]")
    event(0x1074B9B6, "89470c8b4714", "mov [edi+12], eax; mov eax, [edi+0x14]", "O", "esi eax")
    event(0x1074BA53, "89680c80cd08", "mov [eax+12], ebp; or ch, 8", "O", "esi ebp")
    event(0x1074BAB3, "8a4605896e28", "mov al, [esi+5]; mov [esi+0x28], ebp", "O", "esi ebp")
    return hooks, strings
