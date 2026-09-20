import json

rainbow = [
    "#E8384F", # Red
    "#FF8A3D", # Orange
    "#FFC93C", # Yellow
    "#7DC242", # Light Green
    "#17A398", # Teal
    "#3EA0F0", # Sky Blue
    "#3B4EDB", # Royal Blue
    "#9B5DE5", # Purple
    "#FF7EB6", # Pink
]

def get_char_strokes(char):
    c = char
    if c == 'W':
        return [[[0.0, 0.0], [0.25, 1.0], [0.5, 0.35], [0.75, 1.0], [1.0, 0.0]]]
    elif c == 'e':
        return [[[0.1, 0.62], [0.88, 0.62], [0.82, 0.32], [0.5, 0.25], [0.18, 0.4], [0.1, 0.65], [0.22, 0.95], [0.65, 1.0], [0.9, 0.88]]]
    elif c == 'l':
        return [[[0.45, 0.0], [0.45, 0.9], [0.7, 1.0]]]
    elif c == 'c':
        return [[[0.85, 0.38], [0.55, 0.25], [0.2, 0.38], [0.1, 0.65], [0.2, 0.92], [0.55, 1.0], [0.85, 0.92]]]
    elif c == 'o':
        return [[[0.5, 0.25], [0.2, 0.38], [0.1, 0.65], [0.2, 0.92], [0.5, 1.0], [0.8, 0.92], [0.9, 0.65], [0.8, 0.38], [0.5, 0.25]]]
    elif c == 'm':
        return [
            [[0.12, 0.35], [0.12, 1.0]],
            [[0.12, 0.55], [0.3, 0.28], [0.5, 0.48], [0.5, 1.0]],
            [[0.5, 0.55], [0.7, 0.28], [0.88, 0.48], [0.88, 1.0]]
        ]
    elif c == ',':
        return [[[0.45, 0.92], [0.55, 1.05], [0.35, 1.25]]]
    elif c == 'I':
        return [
            [[0.15, 0.0], [0.85, 0.0]],
            [[0.5, 0.0], [0.5, 1.0]],
            [[0.15, 1.0], [0.85, 1.0]]
        ]
    elif c in ("’", "'"):
        return [[[0.5, 0.0], [0.65, 0.12], [0.35, 0.28]]]
    elif c == 'R':
        return [
            [[0.15, 0.0], [0.15, 1.0]],
            [[0.15, 0.0], [0.68, 0.0], [0.9, 0.22], [0.7, 0.48], [0.15, 0.48]],
            [[0.5, 0.48], [0.88, 1.0]]
        ]
    elif c == 'a':
        return [
            [[0.82, 0.45], [0.55, 0.28], [0.2, 0.4], [0.1, 0.65], [0.22, 0.95], [0.62, 1.0], [0.82, 0.85]],
            [[0.82, 0.32], [0.82, 1.0]]
        ]
    elif c == 'P':
        return [
            [[0.15, 0.0], [0.15, 1.0]],
            [[0.15, 0.0], [0.72, 0.0], [0.92, 0.25], [0.72, 0.52], [0.15, 0.52]]
        ]
    elif c == 'd':
        return [
            [[0.82, 0.0], [0.82, 1.0]],
            [[0.82, 0.85], [0.62, 1.0], [0.22, 0.95], [0.1, 0.65], [0.2, 0.4], [0.55, 0.28], [0.82, 0.45]]
        ]
    elif c == ':':
        return [
            [[0.5, 0.4]],
            [[0.5, 0.75]]
        ]
    elif c == ')':
        return [[[0.25, 0.05], [0.68, 0.32], [0.78, 0.52], [0.68, 0.75], [0.25, 1.02]]]
    # Line 3 glyphs: C, o, n, e, c, t, W, i, -, F, s, u, p
    elif c == 'C':
        return [[[0.85, 0.25], [0.5, 0.0], [0.15, 0.28], [0.12, 0.72], [0.5, 1.0], [0.85, 0.75]]]
    elif c == 'n':
        return [
            [[0.15, 0.35], [0.15, 1.0]],
            [[0.15, 0.55], [0.45, 0.28], [0.85, 0.5], [0.85, 1.0]]
        ]
    elif c == 't':
        return [
            [[0.45, 0.1], [0.45, 0.9], [0.75, 1.0]],
            [[0.15, 0.35], [0.75, 0.35]]
        ]
    elif c == 'W':
        return [[[0.0, 0.0], [0.25, 1.0], [0.5, 0.35], [0.75, 1.0], [1.0, 0.0]]]
    elif c == 'i':
        return [
            [[0.5, 0.15]],
            [[0.5, 0.38], [0.5, 1.0]]
        ]
    elif c == '-':
        return [[[0.2, 0.55], [0.8, 0.55]]]
    elif c == 'F':
        return [
            [[0.2, 0.0], [0.2, 1.0]],
            [[0.2, 0.0], [0.85, 0.0]],
            [[0.2, 0.45], [0.7, 0.45]]
        ]
    elif c == 'r':
        return [
            [[0.2, 0.35], [0.2, 1.0]],
            [[0.2, 0.55], [0.5, 0.3], [0.8, 0.38]]
        ]
    elif c == 'p':
        return [
            [[0.15, 0.35], [0.15, 1.28]],
            [[0.15, 0.45], [0.55, 0.28], [0.85, 0.5], [0.85, 0.85], [0.55, 1.0], [0.15, 0.85]]
        ]
    elif c == 's':
        return [[[0.8, 0.4], [0.5, 0.28], [0.2, 0.42], [0.5, 0.65], [0.8, 0.88], [0.5, 1.0], [0.18, 0.88]]]
    elif c == 'u':
        return [
            [[0.15, 0.35], [0.15, 0.85], [0.5, 1.0], [0.82, 0.85]],
            [[0.82, 0.35], [0.82, 1.0]]
        ]
    return []

def build_three_line_welcome():
    strokes = []

    def add_line(text, start_y, char_w, char_h, total_w, color_start, default_thick=5.0):
        start_x = (320 - total_w) / 2.0
        cur_x = start_x
        col_idx = color_start
        
        for ch in text:
            if ch == ' ':
                cur_x += char_w * 0.7
                continue
            
            c_strokes = get_char_strokes(ch)
            col = rainbow[col_idx % len(rainbow)]
            col_idx += 1
            
            cw = char_w
            if ch in ('l', 'I', ',', "'", "’", ':', ')', 'i', 't', '-'):
                cw = char_w * 0.55
            elif ch in ('W', 'm'):
                cw = char_w * 1.25
            elif ch in ('C', 'F'):
                cw = char_w * 0.95
                
            for s in c_strokes:
                pts = []
                for pt in s:
                    px = round(cur_x + pt[0] * cw, 1)
                    py = round(start_y + pt[1] * char_h, 1)
                    pts.extend([px, py])
                th = default_thick if len(pts) > 2 else (default_thick + 1.2)
                strokes.append({
                    "c": col,
                    "t": th,
                    "p": pts
                })
            cur_x += cw + 3.2

    # Line 1: "Welcome," (char_w=17, char_h=38) -> total_w ~165
    add_line("Welcome,", start_y=26, char_w=17, char_h=38, total_w=165, color_start=0, default_thick=5.5)

    # Line 2: "I’m RoaPad :)" (char_w=16, char_h=36) -> total_w ~215
    add_line("I’m RoaPad :)", start_y=88, char_w=16, char_h=36, total_w=215, color_start=3, default_thick=5.5)

    # Line 3: "Connect Wi-Fi: roapad-setup" (char_w=8.5, char_h=22) -> total_w ~250
    add_line("Connect Wi-Fi: roapad-setup", start_y=164, char_w=8.5, char_h=22, total_w=250, color_start=4, default_thick=3.5)

    # Sparkles & accents
    sparkles = [
        {"c": "#FFC93C", "t": 4.5, "p": [36, 32, 44, 32]},
        {"c": "#FFC93C", "t": 4.5, "p": [40, 26, 40, 38]},
        {"c": "#FF7EB6", "t": 4.5, "p": [276, 34, 284, 34]},
        {"c": "#FF7EB6", "t": 4.5, "p": [280, 28, 280, 40]},
        {"c": "#4de2d6", "t": 4.0, "p": [26, 172, 32, 172]},
        {"c": "#4de2d6", "t": 4.0, "p": [29, 168, 29, 176]},
        {"c": "#ffd154", "t": 4.0, "p": [290, 172, 296, 172]},
        {"c": "#ffd154", "t": 4.0, "p": [293, 168, 293, 176]},
    ]
    strokes.extend(sparkles)

    return {
        "v": 1,
        "w": 320,
        "h": 240,
        "bg": "#FFFFFF",
        "wig": 1,
        "amp": 1.1,
        "fps": 8,
        "frames": 3,
        "s": strokes
    }

if __name__ == "__main__":
    d = build_three_line_welcome()
    with open("/Users/deute1615/wiggle-pad/welcome_drawing.json", "w") as f:
        json.dump(d, f, separators=(',', ':'))
    print(f"Generated 3-line welcome drawing with {len(d['s'])} strokes.")
