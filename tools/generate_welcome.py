import json

# Rainbow colors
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

# Character definitions: list of strokes per character in 0..1 box
def get_char_strokes(char):
    c = char
    if c == 'W':
        return [[[0.0, 0.0], [0.25, 1.0], [0.5, 0.35], [0.75, 1.0], [1.0, 0.0]]]
    elif c == 'e':
        return [
            [[0.1, 0.62], [0.88, 0.62], [0.82, 0.32], [0.5, 0.25], [0.18, 0.4], [0.1, 0.65], [0.22, 0.95], [0.65, 1.0], [0.9, 0.88]]
        ]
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
            [[0.5, 0.4]], # dot 1
            [[0.5, 0.75]] # dot 2
        ]
    elif c == ')':
        return [[[0.25, 0.05], [0.68, 0.32], [0.78, 0.52], [0.68, 0.75], [0.25, 1.02]]]
    return []

def build_welcome_drawing():
    strokes = []
    
    # Line 1: "Welcome,"
    line1 = "Welcome,"
    # Line 2: "I’m RoaPad :)"
    line2 = "I’m RoaPad :)"
    
    def add_line(text, start_y, char_w, char_h, total_w, color_start):
        start_x = (320 - total_w) / 2.0
        cur_x = start_x
        col_idx = color_start
        
        for ch in text:
            if ch == ' ':
                cur_x += char_w * 0.75
                continue
            
            c_strokes = get_char_strokes(ch)
            col = rainbow[col_idx % len(rainbow)]
            col_idx += 1
            
            cw = char_w
            if ch in ('l', 'I', ',', "'", "’", ':', ')'):
                cw = char_w * 0.55
            elif ch in ('W', 'm'):
                cw = char_w * 1.25
                
            for s in c_strokes:
                pts = []
                for pt in s:
                    px = round(cur_x + pt[0] * cw, 1)
                    py = round(start_y + pt[1] * char_h, 1)
                    pts.extend([px, py])
                thickness = 6.0 if len(pts) > 2 else 7.0
                strokes.append({
                    "c": col,
                    "t": thickness,
                    "p": pts
                })
            cur_x += cw + 4.5

    # Line 1: 195 width
    add_line("Welcome,", start_y=42, char_w=20, char_h=46, total_w=195, color_start=0)
    # Line 2: 245 width
    add_line("I’m RoaPad :)", start_y=125, char_w=18, char_h=44, total_w=245, color_start=3)
    
    # Sparkles & accents
    sparkles = [
        {"c": "#FFC93C", "t": 6, "p": [30, 42, 38, 42]},
        {"c": "#FFC93C", "t": 6, "p": [34, 36, 34, 48]},
        {"c": "#FF7EB6", "t": 6, "p": [282, 45, 290, 45]},
        {"c": "#FF7EB6", "t": 6, "p": [286, 39, 286, 51]},
        {"c": "#7DC242", "t": 6, "p": [35, 195, 41, 202, 48, 198]},
        {"c": "#3EA0F0", "t": 6, "p": [278, 195, 286, 195]},
        {"c": "#3EA0F0", "t": 6, "p": [282, 189, 282, 201]},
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
    d = build_welcome_drawing()
    with open("/Users/deute1615/wiggle-pad/welcome_drawing.json", "w") as f:
        json.dump(d, f, separators=(',', ':'))
    print("Welcome drawing generated.")
