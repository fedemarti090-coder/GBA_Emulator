import argparse
from pathlib import Path
from PIL import Image


def convert_ppm_to_png(src: Path, dst: Path, scale: int = 1) -> None:
    with Image.open(src) as img:
        rgb = img.convert("RGB")
        if scale > 1:
            w, h = rgb.size
            rgb = rgb.resize((w * scale, h * scale), resample=Image.Resampling.NEAREST)
        dst.parent.mkdir(parents=True, exist_ok=True)
        rgb.save(dst, format="PNG")


def main() -> None:
    parser = argparse.ArgumentParser(description="Converte file PPM in PNG.")
    parser.add_argument("inputs", nargs="+", type=Path, help="File .ppm da convertire")
    parser.add_argument(
        "--scale",
        type=int,
        default=4,
        help="Fattore di scala nearest-neighbor (default: 4 -> 960x640 per 240x160)",
    )
    parser.add_argument(
        "--out-dir",
        type=Path,
        default=None,
        help="Cartella di output opzionale (default: stessa cartella del file)",
    )
    args = parser.parse_args()

    if args.scale < 1:
        raise ValueError("--scale deve essere >= 1")

    for src in args.inputs:
        if not src.exists():
            print(f"[ERR] File non trovato: {src}")
            continue
        out_dir = args.out_dir if args.out_dir else src.parent
        dst = out_dir / f"{src.stem}.png"
        convert_ppm_to_png(src, dst, scale=args.scale)
        print(f"[OK] {src} -> {dst}")


if __name__ == "__main__":
    main()