#!/usr/bin/env python3
"""Generate radio/src/rtif/rt_image_gen.inc from ModelCoreData and RadioCoreData
and the rules in radio/src/rtif/rt_image_rules.txt, which explains the syntax of
the rules.

usage: generate_rt_image.py <rules file> <compiler flags>
"""

import re
import sys

from clang.cindex import CursorKind, Diagnostic, TypeKind

import find_clang

ROOTS = ("ModelCoreData", "RadioCoreData")

# The marks ENUM(x) of the data structures become readable; the layout stays
# the same
PROBE = """#include "storage/yaml/yaml_defs.h"
#undef ENUM
#define ENUM(label) __attribute__((annotate("enum:" #label)))
#include "edgetx.h"
#include "pulses/afhds3.h"
#include "telemetry/crossfire.h"
enum RtImageConstants : long long {
%s};
"""


def fail(*messages):
    for message in messages:
        print("ERROR: " + message, file=sys.stderr)
    sys.exit(1)


class Rules:
    def __init__(self, path):
        self.fields, self.masks = {}, {}
        self.consts = set()
        self.missing = []
        self.unused = set()  # lines without a field so far

        for nr, line in enumerate(open(path), 1):
            line = line.split("#")[0].strip()
            if not line:
                continue
            m = re.fullmatch(r"(const) (.+)|(mask )?([\w.]+): *(.+)", line)
            if not m:
                fail("%s:%d: syntax" % (path, nr))
            if m[1]:
                self.consts.add(m[2])
            else:
                table, name = self.masks if m[3] else self.fields, m[4]
                if name in table:
                    fail("%s:%d: second rule for %s" % (path, nr, name))
                table[name] = m[5]
                self.unused.add((m[3] or "") + name)

    def field(self, name):
        self.unused.discard(name)
        if name not in self.fields:
            self.missing.append(name)
        return self.fields.get(name, "any")

    def mask(self, name):
        self.unused.discard("mask " + name)
        return self.masks.get(name)

    def constants(self):
        """Names of the const lines and all names in capitals in the rules"""
        text = " ".join([*self.fields.values(), *self.masks.values()])
        return sorted(self.consts | set(re.findall(r"\b[A-Z][A-Z0-9_]+\b", text)))


def is_named(cursor):
    return cursor.spelling and "(" not in cursor.spelling


def fields(record):
    """(cursor, offset in bits) of each field. The members of an anonymous
    union are fields of the record."""
    for c in record.type.get_fields():
        base = c.get_field_offsetof()
        if is_named(c):
            yield c, base
        else:
            for u in c.type.get_fields():
                yield u, base + u.get_field_offsetof()


def element(cursor):
    """(type, number of elements or 0, struct or None) of a field"""
    t, count = cursor.type.get_canonical(), 0
    if t.kind == TypeKind.CONSTANTARRAY:
        t, count = t.element_type.get_canonical(), t.element_count
    return t, count, t.get_declaration() if t.kind == TypeKind.RECORD else None


def block(head, body):
    return [head + " {"] + ["  " + line for line in body] + ["}"]


def each(count, body):
    """body once, or for each i of an array"""
    return block("for (int i = 0; i < %d; i++)" % count, body) if count else body


def function(head, body):
    return "\n".join([head, "{"] + ["  " + line for line in body] + ["}", ""])


class Generator:
    def __init__(self, rules):
        self.rules = rules
        self.structs = []  # names, a struct comes after those it contains
        self.enums = set()
        self.layout = []
        self.checks, self.masks = {}, {}  # struct: function

    def add_struct(self, struct):
        name = struct.spelling
        if name in self.structs:
            return
        check, mask = [], []
        self.add_fields(struct, name, "", 0, check, mask)
        self.structs.append(name)
        self.layout.append("static_assert(sizeof(%s) == %d, RT_IMAGE_LAYOUT_ERROR);"
                           % (name, struct.type.get_size()))
        if check:
            self.checks[name] = function("static int check%s(const %s& d)" % (name, name),
                                         check + ["return -1;"])
        if mask:
            self.masks[name] = function("static void mask%s(%s& d)" % (name, name), mask)

    def add_fields(self, struct, top, union, base, check, mask):
        """union: the member of a union that contains the struct, or empty"""
        for c, offset in fields(struct):
            path = union + c.spelling
            name, access = top + "." + path, "d." + path
            offset += base
            t, count, sub = element(c)
            index, pos = "", str(offset // 8)
            if count:
                index, pos = "[i]", "%s + i * %d" % (pos, t.get_size())

            self.add_layout(top, path, c, offset)
            cond = self.rules.mask(name)
            if cond:
                clear = access + " = 0;"
                if count:
                    clear = "memset(%s, 0, sizeof(%s));" % (access, access)
                mask.append(clear if cond == "always" else "if (%s) %s" % (cond, clear))

            if sub and is_named(sub):
                self.add_struct(sub)
                if sub.spelling in self.checks:
                    check += each(count, [
                        "if (int e = check%s(%s%s); e >= 0) return %s + e;"
                        % (sub.spelling, access, index, pos)])
                if sub.spelling in self.masks:
                    mask += each(count, ["mask%s(%s%s);" % (sub.spelling, access, index)])
                continue

            rule = self.rules.field(name)
            if sub:
                if not rule.startswith("when ") and name not in self.rules.missing:
                    fail("%s: a struct in a union needs 'when <condition>'" % name)
                inner = []
                self.add_fields(sub, top, path + ".", offset, inner, mask)
                cond = rule[len("when "):]
                if inner and cond not in ("any", "true"):
                    inner = block("if (%s)" % cond, inner)
                check += inner
            elif rule != "any":
                rule = re.sub(r"\bv\b", access + index, rule)
                check += each(count, ["if (!(%s)) return %s;" % (rule, pos)])

    def add_layout(self, top, path, c, offset):
        for a in c.get_children():
            if a.kind == CursorKind.ANNOTATE_ATTR and a.spelling.startswith("enum:"):
                self.enums.add(a.spelling[len("enum:"):])
        if c.is_bitfield():
            # C++17 cannot write a second member of a union in a constant
            # expression, so take the type of the member
            union, _, path = path.rpartition(".")
            if union:
                top = "decltype(%s::%s)" % (top, union)
            self.layout.append("RT_IMAGE_BITS(%s, %s, %d);  // bit %d"
                               % (top, path, c.get_bitfield_width(), offset))
        else:
            self.layout.append("RT_IMAGE_FIELD(%s, %s, %d, %d);"
                               % (top, path, offset // 8, c.type.get_size()))

    def crc(self, root):
        """CRC of an image. Needs no second image: only one element at a time
        is copied and masked."""
        body, start = [], 0

        def add_unmasked(end):
            if end > start:
                body.append("crc = crc32Add(crc, (const uint8_t*)&d + %d, %d);" % (start, end - start))

        for c, offset in fields(root):
            _, count, sub = element(c)
            size, pos = c.type.get_size(), offset // 8
            cond = self.rules.mask(root.spelling + "." + c.spelling)
            if cond:
                if c.is_bitfield() or cond != "always":
                    fail("%s.%s: this mask is not supported" % (root.spelling, c.spelling))
                add_unmasked(pos)
                body.append("crc = crc32AddZeros(crc, %d);" % size)
            elif sub and sub.spelling in self.masks:
                add_unmasked(pos)
                body += each(count or 1, [
                    "auto e = d.%s%s;" % (c.spelling, "[i]" if count else ""),
                    "mask%s(e);" % sub.spelling,
                    "crc = crc32Add(crc, &e, sizeof(e));"])
            else:
                continue
            start = pos + size
        add_unmasked(root.type.get_size())
        return function("static uint32_t crc%s(uint32_t crc, const %s& d)" % (root.spelling, root.spelling),
                        body + ["return crc;"])


    def names(self, root):
        """Table of the fields of an image by their first byte"""
        table = {}
        for c, offset in fields(root):
            t, count, _ = element(c)
            rule = self.rules.fields.get(root.spelling + "." + c.spelling)
            line = '{%d, %d, "%s"},' % (offset // 8, t.get_size() if count else 0, c.spelling)
            # Of the bit fields in a byte, the first one that a check can report
            if offset // 8 not in table or (rule and not table[offset // 8][0]):
                table[offset // 8] = (rule, line)
        return "\n".join(["static const FieldName names%s[] = {" % root.spelling]
                         + ["  " + table[pos][1] for pos in sorted(table)] + ["};", ""])


def parse(names, flags):
    """(value of each name, enumerations, structs)"""
    if not find_clang.initLibClang():
        fail("libclang not found")
    args = ["-x", "c++", "-std=c++17"] + flags
    if find_clang.builtin_hdr_path:
        args.append("-I" + find_clang.builtin_hdr_path)
    probe = PROBE % "".join("  c%d = (%s),\n" % c for c in enumerate(names))
    tu = find_clang.index.parse("rt_image_probe.cpp", args, [("rt_image_probe.cpp", probe)])
    errors = [str(d) for d in tu.diagnostics if d.severity >= Diagnostic.Error]
    if errors:
        fail(*errors)

    enums, structs = {}, {}
    for c in tu.cursor.get_children():
        if c.kind == CursorKind.ENUM_DECL and c.is_definition():
            enums[c.spelling] = [(e.enum_value, e.spelling) for e in c.get_children()
                                 if e.kind == CursorKind.ENUM_CONSTANT_DECL]
        elif c.kind == CursorKind.STRUCT_DECL and c.is_definition():
            structs[c.spelling] = c
    values = [value for value, _ in enums["RtImageConstants"]]
    return dict(zip(names, values)), enums, structs


def main():
    rules = Rules(sys.argv[1])
    constants, enums, structs = parse(rules.constants(), sys.argv[2:])

    gen = Generator(rules)
    for root in ROOTS:
        gen.add_struct(structs[root])
    errors = ["no rule for " + name for name in rules.missing]
    errors += ["rule without a field: " + name for name in sorted(rules.unused)]
    errors += ["unknown enumeration: " + name for name in sorted(gen.enums - set(enums))]
    if errors:
        fail(*errors)

    # A rule with the last value of an enumeration has to follow a new one
    for name, rule in rules.fields.items():
        for limit in re.findall(r"\bv <= (\w+)", rule):
            for enum, entries in enums.items():
                last = max(entries)[0]
                if any(e == limit and value < last for value, e in entries):
                    fail("%s: %s is not the last value of %s" % (name, limit, enum))

    # Last value of each enumeration that a field stores
    for name in sorted(gen.enums):
        value, last = max(enums[name], key=lambda e: e[0])
        constants.setdefault(last, value)

    print("// Generated by radio/util/generate_rt_image.py, do not edit.")
    print("// If a check fails or a field changes: add the rule to rt_image_rules.txt and")
    print("// run tools/generate-rt-image.sh (or: just gen-rt-image)\n")
    print("// Layout\n")
    for name, value in constants.items():
        print("static_assert((%s) == %d, RT_IMAGE_LAYOUT_ERROR);" % (name, value))
    print("\n".join(gen.layout))

    print("\n// Checks: offset of the first invalid field, or -1\n")
    print("\n".join(gen.checks.values()))

    print("// CRC without the values that the RT changes itself\n")
    print("\n".join(f for name, f in gen.masks.items() if name not in ROOTS))
    print("\n".join(gen.crc(structs[root]) for root in ROOTS))

    print("#if defined(RTIF_ROLE_UI)")
    print("// First byte, size of an element or 0 if it is no array\n")
    print("struct FieldName {\n  uint16_t offset;\n  uint16_t elementSize;\n  const char* name;\n};\n")
    print("\n".join(gen.names(structs[root]) for root in ROOTS))
    print("#endif")


if __name__ == "__main__":
    main()
