import argparse
import sys

import cv2
import numpy as np


def load_grayscale(path):
    img = cv2.imread(path, cv2.IMREAD_UNCHANGED)

    if img is None:
        raise FileNotFoundError(f"Could not read image: {path}")

    if img.ndim == 3 and img.shape[2] == 4:          # BGRA
        alpha = img[:, :, 3:4].astype(np.float32) / 255.0
        bgr = img[:, :, :3].astype(np.float32)
        composited = bgr * alpha + 255.0 * (1.0 - alpha)
        return cv2.cvtColor(composited.astype(np.uint8), cv2.COLOR_BGR2GRAY)
    if img.ndim == 3:                                # BGR
        return cv2.cvtColor(img, cv2.COLOR_BGR2GRAY)
    return img                                       # already grayscale


def is_on_image_border(x0, y0, x1, y1, w, h):
    if x0 == x1 and x0 in (0, w - 1):
        return True
    if y0 == y1 and y0 in (0, h - 1):
        return True
    return False


def extract_lines(path, threshold=128, invert=False, epsilon=1.5,
                  blur=0, min_length=3.0, drop_border=True):

    gray = load_grayscale(path)
    h, w = gray.shape

    if blur > 0:
        k = blur if blur % 2 == 1 else blur + 1
        gray = cv2.GaussianBlur(gray, (k, k), 0)

    mode = cv2.THRESH_BINARY if invert else cv2.THRESH_BINARY_INV
    _, binary = cv2.threshold(gray, threshold, 255, mode)

    # RETR_LIST gets outer edges and holes alike.
    contours, _ = cv2.findContours(binary, cv2.RETR_LIST, cv2.CHAIN_APPROX_NONE)

    segments = []
    for cnt in contours:
        if cv2.arcLength(cnt, closed=True) < min_length:
            continue

        approx = cv2.approxPolyDP(cnt, epsilon, closed=True).reshape(-1, 2)
        n = len(approx)
        if n < 2:
            continue

        # A closed polygon with n vertices has n edges.
        edge_count = n if n > 2 else 1
        for i in range(edge_count):
            x0, y0 = map(int, approx[i])
            x1, y1 = map(int, approx[(i + 1) % n])
            if (x0, y0) == (x1, y1):
                continue
            if drop_border and is_on_image_border(x0, y0, x1, y1, w, h):
                continue
            segments.append((x0, y0, x1, y1))

    return segments, gray.shape


def to_c_array(segments, name="sprite_lines", source=""):
    out = []
    if source:
        out.append(f"// {source}")
    out.append(f"#define {name.upper()}_COUNT {len(segments)}")
    out.append(f"const short {name}[{name.upper()}_COUNT][4] = {{")
    for x0, y0, x1, y1 in segments:
        out.append(f"    {{{x0}, {y0}, {x1}, {y1}}},")
    out.append("};")
    return "\n".join(out)


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("image", help="Input black & white PNG")
    parser.add_argument("-o", "--output", help="Write to this .txt file instead of the console")
    parser.add_argument("-e", "--epsilon", type=float, default=1.5,
                        help="Simplification tolerance in pixels (default 1.5)")
    parser.add_argument("-t", "--threshold", type=int, default=128,
                        help="Black/white cutoff, 0-255 (default 128)")
    parser.add_argument("--invert", action="store_true",
                        help="Treat white pixels as the sprite")
    parser.add_argument("-b", "--blur", type=int, default=0,
                        help="Gaussian blur kernel size to smooth edges (odd number, 0 = off)")
    parser.add_argument("-m", "--min-length", type=float, default=3.0,
                        help="Ignore contours shorter than this many pixels (default 3)")
    parser.add_argument("-n", "--name", default="sprite_lines",
                        help="C variable name (default sprite_lines)")
    parser.add_argument("--keep-border", action="store_true",
                        help="Keep lines that run along the image edges")
    args = parser.parse_args()

    segments, shape = extract_lines(
        args.image,
        threshold=args.threshold,
        invert=args.invert,
        epsilon=args.epsilon,
        blur=args.blur,
        min_length=args.min_length,
        drop_border=not args.keep_border,
    )

    h, w = shape
    source = f"Generated from {args.image} ({w}x{h}), epsilon={args.epsilon}"
    code = to_c_array(segments, name=args.name, source=source)

    if args.output:
        with open(args.output, "w") as f:
            f.write(code + "\n")
        print(f"Wrote {len(segments)} lines to {args.output}", file=sys.stderr)
    else:
        # Stats go to stderr so the console output stays clean to copy.
        print(code)
        print(f"# {len(segments)} lines", file=sys.stderr)


if __name__ == "__main__":
    main()