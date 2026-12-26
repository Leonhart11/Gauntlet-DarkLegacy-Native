"""The 64-bit build's source passes (build_pc.py --bits 64).

The game's code depends on the GameCube's 4-byte pointers: loaded files are turned into structs with pointers in place,
offsets and sizes are written as numbers, and pointers are kept in u32 fields. In the 64-bit build a pointer therefore
still takes 4 bytes wherever it is stored in memory, and everything the game can point at stays below 2 GB
(port/host/lowmem.c). Every struct keeps the layout of the 32-bit build, so saves, online messages and the game's files are the
same in both.

mark(text): marks each stored pointer of a source file with P32 (clang's __ptr32): fields, globals, statics, arrays of
pointers, locals whose address is taken, and what a pointer to a pointer points at. Most places it misses do
not compile, because clang refuses to mix the two kinds; an explicit cast can still hide one.
fix_ir(text): works around three things clang can't do with such pointers yet: start values with addresses in them,
calls through them, and passing them on to a function that doesn't say their type (printf).
check(text, file): a test wherever a pointer is cut to 4 bytes, so one that doesn't fit is named instead of used.
"""
import re

KEY = {"return", "case", "else", "goto", "sizeof", "if", "while", "for", "do", "switch", "break", "continue", "default", "delete", "new"}
QUAL = r"(?:const|volatile)"


def blank(m):
    return re.sub(r"[^\n]", " ", m.group(0))


def mask(t, macros=False):
    """comments, strings and preprocessor lines (macros: all but #define) blanked, same length"""
    t = re.sub(r'/\*.*?\*/|//[^\n]*|"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'', blank, t, flags=re.S)
    return re.sub(r"^[ \t]*#%s(?:" % (r"(?![ \t]*define)" if macros else "") + r"[^\n\\]|\\.|\\\n)*", blank, t, flags=re.M)


def pointer_types(texts):
    """names of typedefs that are pointers: typedef X* Name;  typedef R (*Name)(...);"""
    out = set()
    for t in texts:
        m = mask(t)
        out.update(re.findall(r"\btypedef\s+[\w\s]+\*\s*(?:const\s+)?(\w+)\s*;", m))
        out.update(re.findall(r"\btypedef\s+[\w\s*]+\(\s*(?:\w+\s+)?\*\s*(\w+)\s*\)\s*\(", m))
        out.update(re.findall(r"\}\s*\w+\s*,\s*\*\s*(\w+)\s*;", m))
    return out


def branches(t):
    """[(place, 'if' | 'else' | 'end')] of the preprocessor's branches"""
    t = re.sub(r"/\*.*?\*/", blank, t, flags=re.S)
    kind = {"if": "if", "ifdef": "if", "ifndef": "if", "else": "else", "elif": "else", "endif": "end"}
    return [(q.start(), kind[q.group(1)]) for q in re.finditer(r"^[ \t]*#[ \t]*(ifdef|ifndef|if|else|elif|endif)\b", t, re.M)]


def scopes(m, br):
    """yields (kind, start, end) of each statement: kind 'file', 'struct' or 'code'; a function's body is given whole as 'body'"""
    stack, start, i, n, paren = ["file"], 0, 0, len(m), 0
    body, br, saved = None, br + [(n + 1, "")], []
    k = 0
    while i < n:
        c = m[i]
        if i == br[k][0]:                       # every branch starts from the braces open at its #if
            if br[k][1] == "if":
                saved.append((list(stack), paren, body))
            elif br[k][1] == "else" and saved:
                stack, paren, body = list(saved[-1][0]), saved[-1][1], saved[-1][2]
            elif saved:
                saved.pop()
            k += 1
        if c in "([":
            paren += 1
        elif c in ")]":
            paren -= 1
        elif c == "{" and paren <= 0:
            head = m[start:i]
            if stack[-1] == "init" or re.search(r"=\s*(?:\([^()]*\)\s*)?$", head):
                stack.append("init")            # a value in braces: the statement goes on
            else:
                if re.search(r"\benum\b[\s\w]*$", head):
                    stack.append("enum")
                elif re.search(r"\b(?:struct|union|class)\b[^()]*$", head):
                    stack.append("struct")
                elif re.search(r"\bextern\s*$", head):
                    stack.append("file")
                else:
                    if stack[-1] != "code" and body is None:
                        body = (i, len(stack))
                    stack.append("code")
                start = i + 1
        elif c == "}" and paren <= 0:
            was = stack.pop() if len(stack) > 1 else "file"
            if was == "code" and body and len(stack) == body[1]:
                yield "body", body[0], i + 1
                body = None
            if was != "init":
                start = i + 1
        elif c == ";" and paren <= 0:
            if stack[-1] != "enum":
                yield stack[-1], start, i + 1
            start = i + 1
        i += 1


HEAD = re.compile(r"\s*(?:(?:public|private|protected)\s*:\s*)*((?:(?:static|extern|register|const|volatile|unsigned|signed|struct|union|inline|long|short|GC_ORDERED_\w+\s*\([^()]*\)"
                  r"|__attribute__\s*\(\(.*?\)\)|__declspec\s*\([^()]*\))\s+)*)([A-Za-z_]\w*)((?:\s+" + QUAL + r")*)(?=[\s*(])", re.S)


def split_commas(s):
    out, d, a = [], 0, 0
    for i, c in enumerate(s):
        if c in "([{":
            d += 1
        elif c in ")]}":
            d -= 1
        elif c == "," and d == 0:
            out.append((a, i))
            a = i + 1
    out.append((a, len(s)))
    return out


def mark(t, ptypes, only_shared=False):
    """only_shared: a .c file of the port; just its declarations of the game's variables"""
    m = mask(t)
    br = branches(t)
    put, repl = set(), []

    def declaration(a, b, stored):
        """stored(name, is_array, words): is this variable kept in memory?"""
        s = m[a:b - 1]
        h = HEAD.match(s)
        if not h or h.group(2) in KEY or "typedef" in s[:h.end()]:
            return
        words, at = h.group(1), h.end()
        if h.group(2) == "typedef":
            return
        rest = s[at:]
        f = re.match(r"[\s*]*\(\s*\*(\s*" + QUAL + r")*\s*(\w+)\s*((?:\[[^\]]*\]\s*)*)\)\s*([\[(])", rest)      # a pointer to a function or to an array
        if f:
            if f.group(4) == "[":               # T *(*x)[4]: the array's own pointers
                put.update(a + at + i + 1 for i in range(rest.index("(")) if rest[i] == "*")
            if stored(f.group(2), bool(f.group(3)), words):
                put.add(a + at + rest.index("*", rest.index("(")) + 1)
            return
        first = True
        for x, y in split_commas(rest):
            d = rest[x:y]
            g = re.match(r"((?:\s*\*(?:\s*" + QUAL + r"\b)*)*)\s*(\w+)\s*((?:\[[^\]]*\]\s*)*)", d)
            if not g:
                first = False
                continue
            tail = d[g.end():].lstrip()
            if tail and tail[0] == "(" and not re.match(r"\(|GC_ORDERED|__attribute__", tail):
                continue
            if tail and tail[0] == "(":        # a function
                continue
            if tail and not re.match(r"=|:|GC_ORDERED|__attribute__|AT_ADDRESS|ATTRIBUTE_ALIGN", tail):
                first = False
                continue
            stars = [i for i, c in enumerate(g.group(1)) if c == "*"]
            keep = stored(g.group(2), bool(g.group(3).strip()), words)
            for i in stars[:-1] + (stars[-1:] if keep else []):
                put.add(a + at + x + i + 1)
            if not stars and keep and h.group(2) in ptypes and first and re.match(r"\s", m[a + h.end(2):a + h.end(2) + 1]):
                repl.append((a + h.start(2), a + h.end(2), "__typeof__(*(%s)0) * P32" % h.group(2)))
            first = False

    for kind, a, b in scopes(m, br):
        if only_shared:
            if re.match(r"\s*extern\b", m[a:b]):
                declaration(a, b, lambda n, arr, w: True)
        elif kind in ("struct", "file"):
            declaration(a, b, lambda n, arr, w: True)
    if not only_shared:
        bodies = [(a, b) for kind, a, b in scopes(m, br) if kind == "body"]
        for a, b in bodies:
            body = m[a:b]
            taken = set(re.findall(r"(?<![\w\]&]) ?&\s*\(?(\w+)\b(?!\s*(?:->|\[|\.|\())", re.sub(r"&&", "  ", body)))
            start = 0
            for q in re.finditer(r"[;{}]", body):
                s0, start = start, q.end()
                if q.group(0) == ";":
                    declaration(a + s0, a + q.end(), lambda n, arr, w: arr or n in taken or "static" in w or "extern" in w)
                elif q.group(0) == "{" and re.search(r"=\s*$", body[s0:q.start()]):   # T* x[] = {...}
                    declaration(a + s0, a + q.end(), lambda n, arr, w: arr or n in taken or "static" in w)
        mm = mask(t, True)
        # pointers to pointers anywhere: parameters, casts, results; parameters that are arrays of pointers; sizeof(T*)
        for q in re.finditer(r"\b(\w+)(\s*(?:" + QUAL + r"\s*)?\*)\s*(?:" + QUAL + r"\s*)?\*", mm):
            if q.group(1) not in KEY and re.search(r"[(,;{}]\s*(?:(?:static|extern|register|inline|const|volatile|struct|unsigned|signed)\s+)*$|^\s*(?:(?:static|extern|inline|const|struct)\s+)*$",
                                                   mm[max(0, q.start() - 80):q.start()]):
                put.add(q.end(2))
        for q in re.finditer(r"[(,]\s*(?:(?:const|struct|unsigned)\s+)*\w+(\s*\*)\s*(?:const\s+)?\w+\s*\[[^\]]*\]\s*(?=[,)])", mm):
            if not any(a < q.start() < b for a, b in bodies):
                put.add(q.end(1))
        for q in re.finditer(r"\bsizeof\s*\(\s*(?:(?:const|struct)\s+)*\w+(\s*\*)\s*\)", mm):
            put.add(q.end(1))
        for q in re.finditer(r"\(\s*(?:(?:const|struct)\s+)*\w+(\s*\*)\s*\(\s*\*\s*\w*\s*\)\s*\[", mm):     # (T* (*)[4])
            put.add(q.end(1))
        for q in re.finditer(r"\(\s*(\*)\s*\*\s*\w*\s*\)\s*[\[(]", mm):        # (T (**)[4]), (R (**)(...))
            put.add(q.end(1))
        for q in re.finditer(r"(?<![\w>.])(?:%s)(?=\s*\*)" % "|".join(sorted(ptypes)), mm):               # XPtr*
            if re.search(r"[(,;{}]\s*$|^\s*$", mm[max(0, q.start() - 80):q.start()]):
                repl.append((q.start(), q.end(), "__typeof__(*(%s)0) * P32" % q.group(0)))
        for q in re.finditer(r"\bdelete\b(?:\s*\[\s*\])?\s*([^;()\[\]\s][^;()\[\]]*?)\s*;", m):       # clang has no delete for the short kind
            repl.append((q.start(1), q.end(1), "PcWide(%s)" % q.group(1)))
    edits = [(p, p, " P32 ") for p in put] + repl
    for a, b, s in sorted(edits, reverse=True):
        t = t[:a] + s + t[b:]
    return t


AS = "addrspace(270)"


def same_order(t):
    """Some of the game's code reaches one global from another, and the 32-bit build keeps them side by side as declared.
    For x86-64 clang starts every array of 16 bytes and more at a multiple of 16; back to what its members need."""
    out = []
    for line in t.split("\n"):
        if ", align 16" in line or " align 16 " in line:
            if line.startswith("@"):
                g = re.search(r" (?:global|constant) (?:\[\d+ x )*(i8|i16|i32|i64|float|double)\b", line)
                n = {"i8": 1, "i16": 2, "i64": 8, "double": 8}.get(g.group(1), 4) if g else 4
                line = re.sub(r", align 16\b", ", align %d" % n, line)
            elif " alloca " not in line:
                line = re.sub(r"\balign 16\b", "align 1", line)      # what the code may count on
        out.append(line)
    return "\n".join(out)


def natural_order(t):
    """The same for the build with 8-byte pointers: every global at a multiple of what its largest member needs, as in the
    structs that describe several globals as one block. The first of a GC_ORDERED group starts at a multiple of 16, so the
    whole group lies as its struct does."""
    types = {q.group(1): q.group(2) for q in re.finditer(r"^(%[\w.$]+|%\"[^\"]*\") = type (.*)$", t, re.M)}
    known = {}

    def need(ty):
        if ty not in known:
            known[ty] = 1           # a struct holds itself only through a pointer
            names = re.findall(r"%[\w.$]+|%\"[^\"]*\"", ty)
            plain = re.sub(r"%[\w.$]+|%\"[^\"]*\"", " ", ty)
            if plain.strip().startswith("<{"):      # packed: a start value whose parts clang laid out itself
                known[ty] = 8 if re.search(r"\b(?:ptr|i64|double)\b", plain) else 4
            else:
                own = [{"ptr": 8, "i64": 8, "double": 8, "i32": 4, "float": 4, "i16": 2, "i8": 1}[x]
                       for x in re.findall(r"\b(ptr|i64|double|i32|float|i16|i8)\b", plain)]
                known[ty] = max(own + [need(types.get(x, "ptr")) for x in names] + [1])
        return known[ty]

    out = []
    for line in t.split("\n"):
        if line.startswith("@") and re.search(r", align \d+", line):
            g = re.search(r" (?:global|constant) ((?:\[\d+ x )*(?:%[\w.$]+|%\"[^\"]*\"|<?\{.*?\}>?|\w+))", line)
            group = re.search(r'section "\.(?:bss|data)\$\w*?(\d\d)"', line)
            old = int(re.search(r", align (\d+)", line).group(1))
            n = min(old, need(g.group(1))) if g and old == 16 else old
            if group:
                n = 16 if group.group(1) == "01" else max(n, 4)
            line = re.sub(r", align \d+", ", align %d" % n, line)
        elif " align 16" in line and " alloca " not in line and not line.startswith("@"):
            line = re.sub(r"\balign 16\b", "align 1", line)
        out.append(line)
    return "\n".join(out)


def fix_ir(t):
    out, n, seen = [], 0, set()
    for line in t.split("\n"):
        if AS not in line:
            out.append(line)
            continue
        if line.startswith("@") and re.search(r"= .*\b(?:global|constant)\b", line):
            line = re.sub(r"ptr addrspace\(270\) addrspacecast \(ptr (@[\w.$]+|@\"[^\"]*\") to ptr addrspace\(270\)\)",
                          r"i32 trunc (i64 ptrtoint (ptr \1 to i64) to i32)", line)
            line = re.sub(r"ptr addrspace\(270\) addrspacecast \(ptr (getelementptr [^()]*\((?:[^()]|\([^()]*\))*\)) to ptr addrspace\(270\)\)",
                          r"i32 trunc (i64 ptrtoint (ptr \1 to i64) to i32)", line)
            line = re.sub(r"ptr addrspace\(270\) inttoptr \(i(64|32) (-?\d+) to ptr addrspace\(270\)\)", r"i32 \2", line)
            line = line.replace("ptr addrspace(270) null", "i32 0").replace("ptr addrspace(270) undef", "i32 0")
            line = line.replace("ptr addrspace(270)", "i32")
            line = re.sub(r"%((?:struct|union|class)\.[\w.$]+)", r"%P32.\1", line)
            out.append(line)
            continue
        line = re.sub(r"= bitcast (ptr addrspace\(270\) %[\w.]+ to ptr)\b(?! addrspace)", r"= addrspacecast \1", line)
        line = re.sub(r"store ptr addrspace\(270\) addrspacecast \(ptr (@[\w.$]+) to ptr addrspace\(270\)\), ptr",
                      r"store i32 trunc (i64 ptrtoint (ptr \1 to i64) to i32), ptr", line)
        ind = re.match(r"\s*", line).group(0)
        c = re.search(r"\b(?:tail |musttail |notail )?call\b", line)
        if c and "@llvm.dbg" not in line:
            pre = []

            def low(v):
                nonlocal n
                n += 1
                pre.append("%s%%p32.%d = addrspacecast ptr addrspace(270) %s to ptr" % (ind, n, v))
                return "%%p32.%d" % n
            f = re.search(r"call\b(.*?)\baddrspace\(270\) (.*?)(%[\w.]+)\(", line)
            if f and "ptr addrspace(270)" not in line[:f.end()].replace(f.group(0), ""):     # through a stored function pointer
                line = line[:f.start()] + "call" + f.group(1) + f.group(2) + low(f.group(3)) + "(" + line[f.end():]
            if "@llvm.mem" in line:
                line = re.sub(r"(@llvm\.mem\w+(?:\.inline)?)([\w.]+)", lambda q: q.group(1) + q.group(2).replace("p270", "p0"), line)
                line = re.sub(r"ptr addrspace\(270\) ((?:(?:noundef|nonnull|align \d+|captures\(none\)|dereferenceable\(\d+\)) )*)(%[\w.]+|null)",
                              lambda q: "ptr %s%s" % (q.group(1), low(q.group(2)) if q.group(2) != "null" else "null"), line)
            elif "@llvm." not in line:
                v = re.search(r"\.\.\.\) ?|call [^@%]*%?[^(]*\(", line)
                a = line.find("(", line.rfind("...)") + 4) if "...)" in line else -1
                if a >= 0:
                    line = line[:a] + re.sub(r"ptr addrspace\(270\) ((?:(?:noundef|nonnull) )*)(%[\w.]+)",
                                             lambda q: "ptr %s%s" % (q.group(1), low(q.group(2))), line[a:])
            out += pre
        elif line.startswith("declare") and "@llvm.mem" in line:
            line = line.replace("ptr addrspace(270)", "ptr")
            line = re.sub(r"(@llvm\.mem\w+)([\w.]+)", lambda q: q.group(1) + q.group(2).replace("p270", "p0"), line)
        out.append(line)
    out = [x for x in out if not (x.startswith("declare") and "@llvm.mem" in x) or not (x.split("(")[0] in seen or seen.add(x.split("(")[0]))]
    # the integer twins of the types used in start values
    text = "\n".join(out)
    used = set(re.findall(r"%P32\.((?:struct|union|class)\.[\w.$]+)", text))
    types = {}
    for q in re.finditer(r"^%((?:struct|union|class)\.[\w.$]+) = type (.*)$", text, re.M):
        types[q.group(1)] = q.group(2)
    twins, todo = {}, list(used)
    while todo:
        k = todo.pop()
        if k in twins or k not in types:
            continue
        b = types[k].replace("ptr addrspace(270)", "i32")
        todo += re.findall(r"%((?:struct|union|class)\.[\w.$]+)", b)
        twins[k] = re.sub(r"%((?:struct|union|class)\.[\w.$]+)", r"%P32.\1", b)
    twin = "".join("%%P32.%s = type %s\n" % kv for kv in sorted(twins.items()))
    return re.sub(r"^(target triple = .*\n)", lambda q: q.group(1) + twin, text, count=1, flags=re.M)


def check(t, src):
    """low_pointer_lost (port/host/lowmem.c) hears of a pointer that doesn't fit, with the place: file, function, target"""
    lines, out, names, fn = t.split("\n"), [], [], ""
    cut = re.compile(r"\s*%([\w.]+) = addrspacecast ptr (%[\w.]+) to ptr addrspace\(270\)")
    num = re.compile(r"\s*%([\w.]+) = ptrtoint ptr (%[\w.]+) to i(32|64)\b")
    for i, line in enumerate(lines):
        if line.startswith("define "):
            line = line.replace("define available_externally ", "define internal ")   # C99 inline: the tests may keep it from being inlined
            fn = re.search(r"@\"?([\w.$?@]+)", line).group(1)
        q = cut.match(line)
        p = None if q else num.match(line)
        if p and p.group(3) == "64" and not any("trunc i64 %%%s to i32" % p.group(1) in x for x in lines[i + 1:i + 4]):
            p = None
        q = q or p
        if q:
            to = q.group(2)
            for x in lines[i + 1:i + 6]:       # what it is stored in
                g = re.search(r"store (?:ptr addrspace\(270\)|i32) %[\w.]+, ptr (?:addrspace\(270\) )?([%@][\w.]+)", x)
                if g:
                    to += " -> " + g.group(1)
                    break
            text = "%s: %s: %s" % (src, fn, to)
            out.append("  call void @pc.fits(ptr %s, ptr @pc.site.%d, i32 %d)" % (q.group(2), len(names), 0 if p else 1))
            names.append(text)
        out.append(line)
    if not names:
        return t
    sites = ["@pc.site.%d = private unnamed_addr constant [%d x i8] c\"%s\\00\"" % (i, len(s) + 1, s) for i, s in enumerate(names)]
    return "\n".join(out + sites) + """
define internal void @pc.fits(ptr %p, ptr %site, i32 %stop) alwaysinline nounwind {
entry:
  %a = ptrtoint ptr %p to i64
  %b = trunc i64 %a to i32
  %c = sext i32 %b to i64
  %ok = icmp eq i64 %a, %c
  br i1 %ok, label %done, label %lost, !prof !{!"branch_weights", i32 100000, i32 1}
lost:
  call void @low_pointer_lost(ptr %p, ptr %site, i32 %stop)
  br label %done
done:
  ret void
}
declare void @low_pointer_lost(ptr, ptr, i32)
"""
