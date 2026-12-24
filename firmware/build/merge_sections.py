import re
import sys

HEADER = re.compile(r"^\s*(\.[A-Za-z0-9_.]+)\s*(\(NOLOAD\))?\s*:")


def find_blocks(lines):
    blocks, i = [], 0
    while i < len(lines):
        if lines[i].strip() == "SECTIONS":
            depth, j = 0, i + 1
            while True:
                depth += lines[j].count("{") - lines[j].count("}")
                if depth == 0 and "}" in lines[j]:
                    break
                j += 1
            blocks.append((i, j))
            i = j
        i += 1
    return blocks


def parse_block(lines, start, end):
    items, i = [], start + 2
    while i < end:
        m = HEADER.match(lines[i])
        if m:
            j, depth, opened = i, 0, False
            while True:
                depth += lines[j].count("{") - lines[j].count("}")
                opened = opened or "{" in lines[j]
                if opened and depth == 0:
                    break
                j += 1
            items.append(("section", m.group(1), i, j))
            i = j + 1
        else:
            if lines[i].strip():
                items.append(("stmt", lines[i], i, i))
            i += 1
    return items


def body(lines, s, e):
    text = "\n".join(lines[s:e + 1])
    return text[text.index("{") + 1:text.rindex("}")]


def merge(text):
    lines = text.split("\n")
    blocks = find_blocks(lines)
    first = parse_block(lines, *blocks[0])
    first_sections = {name: (s, e) for kind, name, s, e in first if kind == "section"}
    extra = {name: [] for name in first_sections}
    loose = []
    for start, end in blocks[1:]:
        for kind, name, s, e in parse_block(lines, start, end):
            if kind == "section":
                if name not in first_sections:
                    sys.exit("no target for " + name)
                extra[name].append(body(lines, s, e))
            else:
                loose.append(name)
    out = list(lines)
    for name, (s, e) in sorted(first_sections.items(), key=lambda kv: -kv[1][1]):
        if extra[name]:
            close = out[e]
            k = close.rindex("}")
            out[e] = close[:k] + "\n".join(extra[name]) + "\n" + close[k:]
    removed = set()
    for start, end in blocks[1:]:
        removed.update(range(start, end + 1))
    first_end = blocks[0][1]
    result = []
    for i, l in enumerate(out):
        if i not in removed:
            result.append(l)
        if i == first_end:
            result.extend(stmt.strip() for stmt in loose)
    return "\n".join(result), loose


if __name__ == "__main__":
    merged, loose = merge(open(sys.argv[1]).read())
    open(sys.argv[2], "w").write(merged)
    print("loose statements", len(loose))
    for l in loose:
        print("  ", l.strip())
