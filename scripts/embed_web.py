import re
from pathlib import Path

Import("env")

project = Path(env.subst("$PROJECT_DIR"))
web_dir = project / "web"
out = project / "include" / "web_assets.h"

assets = [
    ("HUD_CSS", "hud.css", "css"),
    ("WIFI_HTML", "wifi.html", "html"),
    ("CONNECTING_HTML", "connecting.html", "html"),
    ("INDEX_HTML", "index.html", "html"),
]


def compact_css(css: str) -> str:
    css = re.sub(r"\s+", " ", css)
    css = re.sub(r"\s*([{}:;,])\s*", r"\1", css)
    return css.strip()


def compact_js(js: str) -> str:
    strings = []

    def protect(match: re.Match) -> str:
        strings.append(match.group(0))
        return f"\x00{len(strings) - 1}\x00"

    result = re.sub(
        r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|`(?:\\.|[^`\\])*`',
        protect,
        js,
        flags=re.S,
    )
    result = re.sub(r"/\*.*?\*/", "", result, flags=re.S)
    result = re.sub(r"//[^\n]*", "", result)
    result = re.sub(r"\s+", " ", result)
    result = re.sub(
        r"\s*([{}()\[\];,=+\-*/<>!&|?:])\s*",
        r"\1",
        result,
    ).strip()
    return re.sub(
        r"\x00(\d+)\x00",
        lambda match: strings[int(match.group(1))],
        result,
    )


def compact_html(html: str) -> str:
    html = re.sub(r"<!--.*?-->", "", html, flags=re.S)

    protected = []

    def protect(match: re.Match) -> str:
        tag = match.group(1)
        attrs = match.group(2)
        inner = match.group(3)
        lower_tag = tag.lower()
        if lower_tag == "style":
            inner = compact_css(inner)
        elif lower_tag == "script":
            inner = compact_js(inner)
        # pre/textarea whitespace is significant; keep it as-is.
        protected.append(f"<{tag}{attrs}>{inner}</{tag}>")
        return f"\x00{len(protected) - 1}\x00"

    html = re.sub(
        r"<(pre|textarea|script|style)(\b[^>]*)>(.*?)</\1>",
        protect,
        html,
        flags=re.S | re.I,
    )

    # Collapse remaining whitespace, then remove whitespace between tags.
    html = re.sub(r"\s+", " ", html)
    html = re.sub(r">\s+<", "><", html).strip()

    return re.sub(
        r"\x00(\d+)\x00",
        lambda match: protected[int(match.group(1))],
        html,
    )


parts = ["#pragma once\n"]
for name, filename, kind in assets:
    source = (web_dir / filename).read_text(encoding="utf-8")
    if kind == "css":
        source = compact_css(source)
    else:
        source = compact_html(source)
    if ')HTML"' in source:
        raise RuntimeError(f"{filename} contains raw-string terminator")
    parts.append(f'static const char {name}[] = R"HTML({source})HTML";\n')

content = "\n".join(parts)
if not out.exists() or out.read_text(encoding="utf-8") != content:
    out.write_text(content, encoding="utf-8")
