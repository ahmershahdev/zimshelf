# SPDX-License-Identifier: GPL-3.0-or-later
"""Apply ZimShelf branding to an existing local noVNC preview."""

from pathlib import Path
import re
import shutil
import sys


def brand(web_root, logo):
    main = web_root / "vnc.html"
    if not main.is_file() or not (web_root / "app" / "ui.js").is_file():
        raise ValueError("Expected a noVNC web root with vnc.html and app/ui.js")
    shutil.copyfile(logo, web_root / "zimshelf-logo.png")
    (web_root / "robots.txt").write_text("User-agent: *\nDisallow: /\n", encoding="utf-8")
    icon_links = re.compile(r'^\s*<link rel="(?:icon|apple-touch-icon)"[^>]*>\n?', re.MULTILINE)
    robots = re.compile(r'^\s*<meta name="robots"[^>]*>\n?', re.MULTILINE)
    old_logo = re.compile(r'(<(h1|p) class="noVNC_logo"[^>]*>).*?(</\2>)', re.DOTALL)
    for name in ("vnc.html", "vnc_auto.html", "vnc_lite.html"):
        page = web_root / name
        if not page.is_file():
            continue
        html = page.read_text(encoding="utf-8")
        html = robots.sub("", icon_links.sub("", html))
        html = re.sub(r"<title>[^<]*</title>", "<title>ZimShelf Preview</title>", html, count=1)
        html = html.replace("initial-scale=1.0, maximum-scale=1.0, user-scalable=no", "initial-scale=1.0")
        head = (
            '\n    <meta name="robots" content="noindex,nofollow">\n'
            '    <link rel="icon" type="image/png" href="zimshelf-logo.png">\n'
            '    <link rel="apple-touch-icon" href="zimshelf-logo.png">\n'
        )
        html = html.replace("</head>", head + "</head>", 1)
        html = old_logo.sub(
            r'\1<img src="zimshelf-logo.png" alt="" width="30" height="30"> ZimShelf\3', html
        )
        page.write_text(html, encoding="utf-8")


if __name__ == "__main__":
    brand(*(Path(value) for value in sys.argv[1:]))
