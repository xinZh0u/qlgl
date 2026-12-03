#!/usr/bin/env python3
"""Widget manifest 构建期生成器。

把包里的 `manifest.json` 校验后生成 C 表，消灭"每个 Widget 手写一份
QLWidgetManifest"的样板。生成物只依赖公开头文件 <qlgl/qlgl.h>。

    qlwidget.py check    widgets/button.json
    qlwidget.py manifest widgets/button.json --out build/

生成两个文件（文件名取 JSON 的 stem）：

    <stem>_manifest.h   符号声明 + 注册函数
    <stem>_manifest.c   QLWidgetManifest / props / events / slots

C 符号名取 JSON 里的 `c_name`（缺省由 id 推导）。模板型包（没有 C 行为）
会生成一个只带 manifest 的 QLWidgetBehavior；有 `behavior` 字段时只声明
外部符号，由包自己的 C 实现。

设计原则和 qlgl 其它构建期工具一致：**明确失败**。未知字段、类型拼错、
重名、非法 ABI 都直接报错退出，不生成"半对"的东西。
"""

import argparse
import json
import os
import re
import sys

API_STRING = "qlgl-widget-abi-1"

PROP_TYPES = {
    "int": "QL_WIDGET_PROP_INT",
    "bool": "QL_WIDGET_PROP_BOOL",
    "text": "QL_WIDGET_PROP_TEXT",
}

TOP_KEYS = {
    "id", "name", "version", "api", "implements",
    "host_class", "behavior", "c_name", "props", "events", "slots",
}

IDENT_RE = re.compile(r"^[A-Za-z_][A-Za-z0-9_]*$")
ID_RE = re.compile(r"^[a-z0-9][a-z0-9_.-]*$")
IMPL_RE = re.compile(r"^[a-z][a-z0-9_-]*$")
CLASS_RE = re.compile(r"^[A-Za-z_][A-Za-z0-9_-]*$")
NAME_RE = re.compile(r"^[A-Za-z0-9_.:@/-]+$")


class ManifestError(Exception):
    pass


def _dup_check(pairs):
    out = {}
    for key, value in pairs:
        if key in out:
            raise ManifestError("重复的 JSON 字段：%s" % key)
        out[key] = value
    return out


def load_json(path):
    try:
        with open(path, "r", encoding="utf-8") as f:
            return json.load(f, object_pairs_hook=_dup_check)
    except OSError as e:
        raise ManifestError("读不了 %s：%s" % (path, e))
    except json.JSONDecodeError as e:
        raise ManifestError("%s 不是合法 JSON：%s" % (path, e))


def require_str(obj, key, where, pattern=None, what=""):
    value = obj.get(key)
    if not isinstance(value, str) or value == "":
        raise ManifestError("%s.%s 必须是非空字符串" % (where, key))
    if pattern is not None and not pattern.match(value):
        raise ManifestError("%s.%s 非法（%s）：%r" % (where, key, what, value))
    return value


def check_unknown(obj, allowed, where):
    extra = sorted(set(obj) - allowed)
    if extra:
        raise ManifestError("%s 有未知字段：%s" % (where, ", ".join(extra)))


def validate(m):
    if not isinstance(m, dict):
        raise ManifestError("manifest 根节点必须是对象")
    check_unknown(m, TOP_KEYS, "manifest")

    wid = require_str(m, "id", "manifest", ID_RE, "小写字母/数字/._-，建议带命名空间")
    require_str(m, "name", "manifest")
    require_str(m, "version", "manifest", re.compile(r"^[0-9A-Za-z][0-9A-Za-z.+-]*$"))
    api = require_str(m, "api", "manifest")
    if api != API_STRING:
        raise ManifestError(
            "manifest.api 必须是 %r（当前 %r）；Widget ABI 变了要整体升级"
            % (API_STRING, api))
    require_str(m, "implements", "manifest", IMPL_RE, "小写能力名")

    if "host_class" in m:
        require_str(m, "host_class", "manifest", CLASS_RE, "CSS class 名")
    behavior = None
    if "behavior" in m:
        behavior = require_str(m, "behavior", "manifest", IDENT_RE, "C 标识符")

    c_name = m.get("c_name")
    if c_name is not None:
        if not isinstance(c_name, str) or not IDENT_RE.match(c_name):
            raise ManifestError("manifest.c_name 必须是 C 标识符")
    else:
        c_name = re.sub(r"[^A-Za-z0-9_]", "_", wid)
        if not c_name or c_name[0].isdigit():
            c_name = "qlx_" + c_name
    if not IDENT_RE.match(c_name):
        raise ManifestError("推导出的 c_name 非法：%r" % c_name)

    props = m.get("props", [])
    if not isinstance(props, list):
        raise ManifestError("manifest.props 必须是数组")
    seen = set()
    norm_props = []
    for i, p in enumerate(props):
        where = "props[%d]" % i
        if not isinstance(p, dict):
            raise ManifestError("%s 必须是对象" % where)
        check_unknown(p, {"name", "type"}, where)
        name = require_str(p, "name", where, NAME_RE, "属性名")
        if name in seen:
            raise ManifestError("props 重名：%s" % name)
        seen.add(name)
        ptype = p.get("type")
        if ptype not in PROP_TYPES:
            raise ManifestError(
                "%s.type 必须是 int/bool/text（当前 %r）" % (where, ptype))
        norm_props.append((name, ptype))

    events = m.get("events", [])
    if not isinstance(events, list):
        raise ManifestError("manifest.events 必须是数组")
    seen = set()
    norm_events = []
    for i, e in enumerate(events):
        where = "events[%d]" % i
        if isinstance(e, str):
            name = e
        elif isinstance(e, dict):
            check_unknown(e, {"name"}, where)
            name = e.get("name")
        else:
            raise ManifestError("%s 必须是字符串或 {\"name\": ...}" % where)
        if not isinstance(name, str) or not NAME_RE.match(name):
            raise ManifestError("%s 事件名非法" % where)
        if name in seen:
            raise ManifestError("events 重名：%s" % name)
        seen.add(name)
        norm_events.append(name)

    slots = m.get("slots", [])
    if not isinstance(slots, list):
        raise ManifestError("manifest.slots 必须是数组")
    seen = set()
    norm_slots = []
    for i, s in enumerate(slots):
        where = "slots[%d]" % i
        if not isinstance(s, dict):
            raise ManifestError("%s 必须是对象" % where)
        check_unknown(s, {"name", "required"}, where)
        name = require_str(s, "name", where, NAME_RE, "slot 名")
        if name in seen:
            raise ManifestError("slots 重名：%s" % name)
        seen.add(name)
        req = s.get("required", False)
        if not isinstance(req, bool):
            raise ManifestError("%s.required 必须是布尔值" % where)
        norm_slots.append((name, req))

    return {
        "id": wid,
        "name": m["name"],
        "version": m["version"],
        "api": api,
        "implements": m["implements"],
        "host_class": m.get("host_class"),
        "behavior": behavior,
        "c_name": c_name,
        "props": norm_props,
        "events": norm_events,
        "slots": norm_slots,
    }


def c_string(s):
    out = []
    for ch in s:
        if ch == "\\":
            out.append("\\\\")
        elif ch == '"':
            out.append('\\"')
        elif ch == "\n":
            out.append("\\n")
        elif ch == "\t":
            out.append("\\t")
        elif ord(ch) < 0x20:
            out.append("\\x%02x" % ord(ch))
        else:
            out.append(ch)
    return '"' + "".join(out) + '"'


def c_opt_string(s):
    return "NULL" if s is None else c_string(s)


def emit_header(m, stem):
    guard = (m["c_name"].upper() + "_MANIFEST_H")
    lines = [
        "/* 由 tools/qlwidget/qlwidget.py 从 %s 生成；不要手改。 */" % (stem + ".json"),
        "#ifndef " + guard,
        "#define " + guard,
        "",
        "#include <qlgl/qlgl.h>",
        "",
        "extern const QLWidgetManifest %s_manifest;" % m["c_name"],
    ]
    if m["behavior"]:
        lines.append("extern const QLWidgetBehavior %s;" % m["behavior"])
    else:
        lines.append("extern const QLWidgetBehavior %s_behavior;" % m["c_name"])
    lines += [
        "",
        "/* 注册这个包；返回 QL_ERR_EXISTS 表示已注册过（幂等用法可直接忽略） */",
        "QLErr %s_register(void);" % m["c_name"],
        "",
        "#endif /* %s */" % guard,
        "",
    ]
    return "\n".join(lines)


def emit_api_header(m, stem):
    """类型化薄封装：set/get/on + bind，不引入第二套运行时。"""
    c = m["c_name"]
    guard = (c.upper() + "_API_H")
    lines = [
        "/* 由 tools/qlwidget/qlwidget.py 从 %s 生成；不要手改。 */" % (stem + ".json"),
        "#ifndef " + guard,
        "#define " + guard,
        "",
        "#include <qlgl/qlgl.h>",
        "",
        "/* 只是 QLWidget 的别名；typed API 不改变 ABI。 */",
        "typedef QLWidget %s_t;" % c,
        "",
        "static inline %s_t *%s_bind(QLUIRoot *ui, const char *id)"
        % (c, c),
        "{",
        "    return (%s_t *)ql_widget_bind(ui, id);" % c,
        "}",
        "",
    ]
    for name, ptype in m["props"]:
        if ptype == "int":
            lines += [
                "static inline QLErr %s_set_%s(%s_t *w, int value)" % (c, name, c),
                "{",
                '    return ql_widget_set_int(w, "%s", value);' % name,
                "}",
                "static inline QLErr %s_get_%s(%s_t *w, int *out)" % (c, name, c),
                "{",
                '    return ql_widget_get_int(w, "%s", out);' % name,
                "}",
                "",
            ]
        elif ptype == "bool":
            lines += [
                "static inline QLErr %s_set_%s(%s_t *w, int value)" % (c, name, c),
                "{",
                '    return ql_widget_set_bool(w, "%s", value);' % name,
                "}",
                "static inline QLErr %s_get_%s(%s_t *w, int *out)" % (c, name, c),
                "{",
                '    return ql_widget_get_bool(w, "%s", out);' % name,
                "}",
                "",
            ]
        elif ptype == "text":
            lines += [
                "static inline QLErr %s_set_%s(%s_t *w, const char *value)"
                % (c, name, c),
                "{",
                '    return ql_widget_set_text(w, "%s", value);' % name,
                "}",
                "static inline QLErr %s_get_%s(%s_t *w, const char **out)"
                % (c, name, c),
                "{",
                '    return ql_widget_get_text(w, "%s", out);' % name,
                "}",
                "",
            ]
    for name in m["events"]:
        lines += [
            "static inline QLErr %s_on_%s(%s_t *w, ql_widget_event_cb cb,"
            % (c, name, c),
            "                               void *user)",
            "{",
            '    return ql_widget_on(w, "%s", cb, user);' % name,
            "}",
            "",
        ]
    lines += ["#endif /* %s */" % guard, ""]
    return "\n".join(lines)


def emit_source(m, stem):
    c = m["c_name"]
    lines = [
        "/* 由 tools/qlwidget/qlwidget.py 从 %s 生成；不要手改。 */" % (stem + ".json"),
        '#include <qlgl/qlgl.h>',
        '#include "%s_manifest.h"' % stem,
        "",
    ]
    if m["props"]:
        lines.append("static const QLWidgetProp s_props[] = {")
        for name, ptype in m["props"]:
            lines.append("    { .name = %s, .type = %s },"
                         % (c_string(name), PROP_TYPES[ptype]))
        lines.append("};")
        lines.append("")
    if m["events"]:
        lines.append("static const QLWidgetEvent s_events[] = {")
        for name in m["events"]:
            lines.append("    { .name = %s }," % c_string(name))
        lines.append("};")
        lines.append("")
    if m["slots"]:
        lines.append("static const QLWidgetSlot s_slots[] = {")
        for name, req in m["slots"]:
            lines.append("    { .name = %s, .required = %d },"
                         % (c_string(name), 1 if req else 0))
        lines.append("};")
        lines.append("")

    lines += [
        "const QLWidgetManifest %s_manifest = {" % c,
        "    .id = %s," % c_string(m["id"]),
        "    .name = %s," % c_string(m["name"]),
        "    .version = %s," % c_string(m["version"]),
        "    .api = %s," % c_string(m["api"]),
        "    .implements = %s," % c_string(m["implements"]),
        "    .host_class = %s," % c_opt_string(m["host_class"]),
        "    .props = %s," % ("s_props" if m["props"] else "NULL"),
        "    .prop_count = %d," % len(m["props"]),
        "    .events = %s," % ("s_events" if m["events"] else "NULL"),
        "    .event_count = %d," % len(m["events"]),
        "    .slots = %s," % ("s_slots" if m["slots"] else "NULL"),
        "    .slot_count = %d," % len(m["slots"]),
        "};",
        "",
    ]

    if not m["behavior"]:
        lines += [
            "/* 模板型包：没有 C 行为，只导出 manifest */",
            "const QLWidgetBehavior %s_behavior = {" % c,
            "    .abi = QL_WIDGET_ABI,",
            "    .manifest = &%s_manifest," % c,
            "};",
            "",
        ]

    behavior_sym = m["behavior"] or (c + "_behavior")
    lines += [
        "QLErr %s_register(void)" % c,
        "{",
        "    return ql_widget_register(&%s);" % behavior_sym,
        "}",
        "",
    ]
    return "\n".join(lines)


def write_file(path, text):
    os.makedirs(os.path.dirname(os.path.abspath(path)), exist_ok=True)
    tmp = path + ".tmp"
    with open(tmp, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    os.replace(tmp, path)


def cmd_check(args):
    m = validate(load_json(args.json))
    print("%s: ok（%s，%d props / %d events / %d slots）"
          % (args.json, m["id"], len(m["props"]), len(m["events"]),
             len(m["slots"])))
    return 0


def cmd_manifest(args):
    path = args.json
    m = validate(load_json(path))
    stem = args.name if args.name else os.path.splitext(os.path.basename(path))[0]
    if not IDENT_RE.match(stem):
        raise ManifestError(
            "文件名 %r 不能当 C 符号前缀；请把 JSON 改名成合法标识符" % stem)
    out = args.out
    h_path = os.path.join(out, stem + "_manifest.h")
    c_path = os.path.join(out, stem + "_manifest.c")
    api_path = os.path.join(out, stem + "_api.h")
    write_file(h_path, emit_header(m, stem))
    write_file(c_path, emit_source(m, stem))
    write_file(api_path, emit_api_header(m, stem))
    print("%s -> %s, %s, %s" % (path, h_path, c_path, api_path))
    return 0


def main(argv):
    ap = argparse.ArgumentParser(
        description="QLGL Widget manifest 校验与 C 表生成")
    sub = ap.add_subparsers(dest="cmd", required=True)

    p_check = sub.add_parser("check", help="只校验，不生成")
    p_check.add_argument("json")
    p_check.set_defaults(func=cmd_check)

    p_gen = sub.add_parser("manifest", help="生成 <stem>_manifest.c/.h")
    p_gen.add_argument("json")
    p_gen.add_argument("--out", required=True, help="输出目录")
    p_gen.add_argument("--name", default=None,
                       help="输出文件名前缀（默认取 JSON 文件名；"
                            "manifest.json 建议显式指定）")
    p_gen.set_defaults(func=cmd_manifest)

    args = ap.parse_args(argv)
    try:
        return args.func(args)
    except ManifestError as e:
        sys.stderr.write("qlwidget: %s\n" % e)
        return 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
