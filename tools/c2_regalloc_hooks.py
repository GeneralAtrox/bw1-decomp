"""Trace points in MSVC 6.5 c2.dll. See docs/msvc6_register_allocation.md."""

from c2_patch import frame


def instrumentation():
    hooks, strings = [], {}

    def log(at, original, displaced, event, args, setup=""):
        # Arguments are registers or memory, in print order. Load anything
        # stack-relative in setup, before the first push. $ marks a string.
        fields = args.split()
        label = f"fmt{at:x}"
        strings[label] = "@" + event + "".join(" %s" if s.startswith("$") else " %x" for s in fields) + r"\n"
        body = [setup]
        for field in reversed(fields):
            value = field.lstrip("$")
            body.append("push " + ("dword ptr " if value.startswith("[") else "") + value)
        body += [f"push_va {label}", "call logf", f"add esp, {4 * (len(fields) + 1)}", "9:"]
        hooks.append((at, original, displaced, "\n".join(body)))

    # Constant descriptor -> hash bucket -> initial range -> LIFO recycle.
    log(0x10758099, "893580c37a10", "mov [0x107ac380], esi", "F", "$[eax+0x18]", "mov eax, [esi]")
    log(0x10728149, "890c8550d77910", "mov [eax*4+0x1079d750], ecx", "H",
        "ecx eax ebx edi $esi", """
        mov edx, [ecx+0x28]
        movzx ebx, byte ptr [edx+8]
        mov edi, [edx+0x18]
        xor esi, esi
        cmp ebx, 7
        je 1f
        mov edx, [edx+0x14]
        cmp ebx, 3
        jne 2f
        mov edx, [edx+8]
        mov edx, [edx]
        mov esi, [edx+0x18]
      2:
        mov edi, [edx+0x28]
      1:
    """)
    log(0x1072F5D9, "c7400c00000000", "mov dword ptr [eax+0xc], 0", "D", "esi [edi+0x1c]")
    log(0x107237DC, "8bcee816000000", "mov ecx, esi; call_va 0x107237f9", "N",
        "[esi+0x1c] edi eax [edi+0x1c] $ecx", """
        mov edi, [esi]
        movzx eax, byte ptr [edi+4]
        xor ecx, ecx
        cmp eax, 4
        jb 1f
        cmp eax, 5
        ja 1f
        mov edx, [edi]
        test edx, edx
        jz 1f
        mov ecx, [edx+0x18]
      1:
    """)
    log(0x10724AD2, "8b0d38e07a10", "mov ecx, [0x107ae038]", "FREED", "edx")
    log(0x1072F667, "8947408b4104", "mov [edi+0x40], eax; mov eax, [ecx+4]", "T", "[edi+0x1c] eax")

    # Splitting can copy the defining sequence into a new range.
    log(0x107223D5, "83ec185355", "sub esp, 0x18; push ebx; push ebp", "W",
        "[ecx+0x1c] [ecx] eax", f"mov eax, {frame(0)}")
    log(0x10721465, "8b4d408bf0", "mov ecx, [ebp+0x40]; mov esi, eax", "T", "[eax+0x1c] [ebp+0x40]")
    log(0x10721530, "8b55408bf0", "mov edx, [ebp+0x40]; mov esi, eax", "T", "[eax+0x1c] [ebp+0x40]")
    log(0x1072639D, "53568b328bc1", "push ebx; push esi; mov esi, [edx]; mov eax, ecx",
        "Y", "[edx+0x1c] [edx+0x3c]")
    # Priority terms. A live-through block pays one negative unit.
    term = "[eax+0x1c] [eax+0xc] esi edi ebp"
    log(0x10725410, "8b580c0faf7818", "mov ebx, [eax+0xc]; imul edi, [eax+0x18]",
        "P", term, "mov edi, [eax+0x18]")
    log(0x10725453, "8a4806f6c110", "mov cl, [eax+6]; test cl, 0x10", "P", term, """
        mov edi, -1
        test byte ptr [eax+6], 0x10
        cmovnz edi, [eax+0x18]
    """)
    log(0x10731D21, "538a59058bc2", "push ebx; mov bl, [ecx+5]; mov eax, edx", "I",
        "[ecx+0x1c] [ecx+0xc] [ecx+0x40] edx")
    # Pop from the queue. Sample the actual runner-up before any split.
    log(0x1072FDFF, "8b463c85c0", "mov eax, [esi+0x3c]; test eax, eax", "R",
        "[esi+0x1c] [esi] [esi+0xc] [esi+0x40] [esi+0x3c] ecx edx edi", """
        mov eax, [esi+0x14]
        xor ecx, ecx
        xor edx, edx
        xor edi, edi
        test eax, eax
        jz 1f
        mov ecx, [eax+0x1c]
        mov edx, [eax+0xc]
        mov edi, [eax+0x40]
      1:
    """)
    log(0x10725EED, "83ec1c5355", "sub esp, 0x1c; push ebx; push ebp", "X",
        "[edx+0x1c] [edx] [edx+0xc] [edx+0x3c]")
    log(0x10762F4A, "5355568bf1", "push ebx; push ebp; push esi; mov esi, ecx", "Z", "[ecx+0x1c]")
    log(0x1073304A, "8be88b453c", "mov ebp, eax; mov eax, [ebp+0x3c]", "J", "[eax+0x1c]")
    # Score updates in the selector, excluding preferences that it skipped.
    log(0x10732FB9, "8b48048b5008", "mov ecx, [eax+4]; mov edx, [eax+8]",
        "A", "0 [ecx+0x1c] edx", "mov ecx, [eax+4]; xor edx, edx; sub edx, [eax+8]")
    log(0x1073301E, "8b4e088b04bd68d87910", "mov ecx, [esi+8]; mov eax, [edi*4+0x1079d868]",
        "A", "[ebp+0x1c] edi [esi+8]")
    log(0x1073308A, "8b44241c8d0480", "mov eax, [esp+0x1c]; lea eax, [eax+eax*4]",
        "K", "[ebp+0x1c] esi [ebp+0x3c]")
    log(0x10733114, "8b4b20895310", "mov ecx, [ebx+0x20]; mov [ebx+0x10], edx", "C",
        "[ebx+0x1c] edi eax [0x1079d86c] [0x1079d870] [0x1079d874] [0x1079d878] "
        "[0x1079d880] [0x1079d884] [0x1079d888]", """
        mov ecx, [ebx+0x20]
        mov ecx, [ecx]
        xor eax, eax
        test ecx, ecx
        jz 1f
        mov eax, [ecx+8]
      1:
    """)
    log(0x10733274, "8bd38b7e20", "mov edx, ebx; mov edi, [esi+0x20]", "LOST",
        "[esi+0x1c] ebx [eax+0x1c]", f"mov eax, {frame(0x24)}")
    log(0x1073CC77, "8914b5ecd67910", "mov [esi*4+0x1079d6ec], edx", "L",
        "esi edx eax [0x1079d710]", f"mov eax, {frame(4)}")

    # Frame list, in walk order and then in packing order. The last three
    # hooks are the writes for each layout direction and temporary symbols.
    log(0x1073C80E, "a120f27910", "mov eax, [0x1079f220]", "M", "edx edi")
    log(0x10733FCC, "a118f27910", "mov eax, [0x1079f218]", "S",
        "esi [esi+0x1c] [esi+0x20] [esi+0x34] eax $ecx", """
        xor ecx, ecx
        mov eax, [esi]
        test eax, eax
        jz 1f
        mov ecx, [eax+0x18]
        mov eax, [eax+0xc]
      1:
    """)
    log(0x1074B749, "8b1524f27910", "mov edx, [0x1079f224]", "G", "ebp [0x1079f224]")
    log(0x1074B7CA, "a128f27910", "mov eax, [0x1079f228]", "G", "ecx edi",
        "mov ecx, " + frame(0x14))
    log(0x1074BB40, "a128f27910", "mov eax, [0x1079f228]", "G", "ebx esi")
    log(0x1074BC2A, "a124f27910", "mov eax, [0x1079f224]", "G", "ebx [0x1079f224]")
    # Large frames reorder the local groups. Read the actual aggregate sizes
    # and counts once, then check the partition decisions independently.
    log(0x1074B8AB, "8b3520f27910", "mov esi, [0x1079f220]", "RESET", "")
    strings["density"] = r"@Q %x %x %x\n"
    log(0x1074B8FB, "e8f0620100", "call_va 0x10761bf0", "SORT", "", """
        mov esi, ecx
        mov edi, edx
        mov ebx, [0x1079f228]
      1:
        cmp esi, edi
        jg 2f
        lea eax, [esi+esi*4]
        lea eax, [ebx+eax*4]
        push dword ptr [eax+12]
        push dword ptr [eax+8]
        push esi
        push_va density
        call logf
        add esp, 16
        inc esi
        jmp 1b
      2:
    """)
    log(0x10761CC2, "83ec148d0489", "sub esp, 0x14; lea eax, [ecx+ecx*4]", "SWAP", "ecx edx")
    log(0x1074B9B6, "89470c8b4714", "mov [edi+0xc], eax; mov eax, [edi+0x14]", "O", "esi eax")
    log(0x1074BA53, "89680c80cd08", "mov [eax+0xc], ebp; or ch, 8", "O", "esi ebp")
    log(0x1074BAB3, "8a4605896e28", "mov al, [esi+5]; mov [esi+0x28], ebp", "O", "esi ebp")

    # Two-register memory operands at live-range binding and encoding.
    log(0x1072AE96, "8b6e188b442414", "mov ebp, [esi+0x18]; mov eax, [esp+0x14]",
        "SRC", "0x1072ae96 eax [eax]", "mov eax, [esi+0x18]")
    log(0x1072B028, "8b7e188b2f", "mov edi, [esi+0x18]; mov ebp, [edi]",
        "SRC", "0x1072b028 [eax] eax", "mov eax, [esi+0x18]")
    for site in (0x1072B4F9, 0x1072B66B):
        log(site, "8bef8b7e18", "mov ebp, edi; mov edi, [esi+0x18]",
            "SRC", f"{site:#x} edi [esi+0x18]")
    log(0x1072B827, "8b4424408b542420", "mov eax, [esp+0x40]; mov edx, [esp+0x20]",
        "PAIR", "ebx ebp edi eax", f"mov eax, {frame(0x18)}")
    for site in (0x1070151F, 0x10726D5E):
        log(site, "8a481089462c", "mov cl, [eax+0x10]; mov [esi+0x2c], eax", "E",
            "esi [esi+0x24] ecx eax edx", f"""
            cmp dword ptr [esi+4], 0x14d
            jne 9f
            mov ecx, [esi+0x28]
            mov edx, {frame(12)}
        """)
    log(0x1072F828, "894518895030", "mov [ebp+0x18], eax; mov [eax+0x30], edx", "V",
        "ebp [eax+0x1c]", "test byte ptr [ebp+0x10], 0x20; jz 9f")
    log(0x1072F7F9, "33c08a4508", "xor eax, eax; mov al, [ebp+8]", "U",
        "ebp [ebp+0x24] [eax+0x14] [edx+0x14] eax edx", """
        cmp dword ptr [ebp+4], 0x14d
        jne 9f
        mov eax, [ebp+0x28]
        mov edx, [ebp+0x2c]
    """)
    log(0x10738B69, "8b562c8bc8", "mov edx, [esi+0x2c]; mov ecx, eax", "B",
        "esi [esi+0x24] [ecx+0x1c] [edx+0x1c] eax ebx edi", """
        mov eax, [esi+0x28]
        mov ebx, [esi+0x2c]
        mov ecx, [eax+0x18]
        mov edx, [ebx+0x18]
        movzx edi, byte ptr [esi+0x10]
    """)
    return hooks, strings
