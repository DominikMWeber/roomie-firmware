#!/usr/bin/env python3
"""
Build script to embed HTML file into C++ header.
Converts data/portal.html to a C string in PROGMEM format.
"""

import os
import gzip
import base64


def embed_html():
    """Read portal.html and embed as C string constant"""
    html_file = "data/portal.html"
    output_file = "src/network/captive_portal/portal_html.h"

    if not os.path.exists(html_file):
        print(f"Warning: {html_file} not found, skipping HTML embedding")
        return

    with open(html_file, "r", encoding="utf-8") as f:
        html_content = f.read()

    # Create header with embedded HTML
    header_content = f"""// Auto-generated file - DO NOT EDIT
// Generated from {html_file}

#ifndef __PORTAL_HTML_H__
#define __PORTAL_HTML_H__

const char PORTAL_HTML[] = R"rawliteral(
{html_content}
)rawliteral";

#endif // __PORTAL_HTML_H__
"""

    # Create output directory if needed
    os.makedirs(os.path.dirname(output_file), exist_ok=True)

    with open(output_file, "w", encoding="utf-8") as f:
        f.write(header_content)

    print(f"✓ Embedded {html_file} -> {output_file}")


if __name__ == "__main__":
    embed_html()
