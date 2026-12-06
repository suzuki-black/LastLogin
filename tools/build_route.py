#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""ナビゲーションモードの道筋（data/nav/route.csv。make route が書く）を、ROM の表 src/data/route.h にする。
1 歩 6 バイト: [種類, 夜, a, b, c の下, c の上]（CHOOSE の本文 id・ASK の時刻は 2 バイト）"""
import sys
from pathlib import Path

KINDS = {"CHOOSE": 1, "ASK": 2, "COPY": 3, "TELL": 4}


def main(out):
    steps = []
    for ln, raw in enumerate(Path("data/nav/route.csv").read_text(encoding="utf-8").splitlines(), 1):
        if not raw.strip() or raw.startswith("#"):
            continue
        f = raw.split(",")
        if f[0] not in KINDS or len(f) != 5:
            sys.exit(f"build_route: data/nav/route.csv:{ln}: 「種類,夜,a,b,c」にする")
        k, night, a, b, c = KINDS[f[0]], int(f[1]), int(f[2]), int(f[3]), int(f[4])
        steps.append([k, night, a, b, c & 255, c >> 8])
    body = ", \\\n    ".join(", ".join(str(v) for v in s) for s in steps)
    Path(out).write_text(
        "/* SPDX-License-Identifier: MIT */\n/* route.h — tools/build_route.py が data/nav/route.csv から書く。手で直さない */\n"
        "#ifndef DATA_ROUTE_H\n#define DATA_ROUTE_H\n"
        "#define NAV_CHOOSE 1\n#define NAV_ASK 2\n#define NAV_COPY 3\n#define NAV_TELL 4\n"
        f"#define ROUTE_STEPS {len(steps)}\n#define ROUTE_DATA \\\n    {body}\n#endif\n", encoding="utf-8")
    print(f"build_route: 道筋 {len(steps)} 歩")


if __name__ == "__main__":
    main(sys.argv[1])
