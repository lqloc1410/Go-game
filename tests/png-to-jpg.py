from pathlib import Path
from PIL import Image, UnidentifiedImageError

IMAGE_EXTS = {".png", ".jpg", ".jpeg", ".webp", ".bmp", ".gif", ".tif", ".tiff"}


def get_image_files(folder: str | Path) -> list[Path]:
    root = Path(folder)
    return sorted(
        p for p in root.rglob("*")
        if p.is_file() and p.suffix.lower() in IMAGE_EXTS
    )


def save_jpg_copies_in_place(folder: str | Path, quality: int = 90) -> list[Path]:
    created: list[Path] = []

    for img_path in get_image_files(folder):
        out_path = img_path.with_suffix(".jpg")

        # Skip if the file is already a JPEG resolving to the same target path
        if out_path.resolve() == img_path.resolve():
            continue

        try:
            with Image.open(img_path) as im:
                im.load()
                rgb_im = im.convert("RGB")
                rgb_im.save(out_path, format="JPEG", quality=quality, optimize=True)
            created.append(out_path)
        except (UnidentifiedImageError, OSError) as exc:
            print(f"Skipped {img_path}: {exc}")

    return created


if __name__ == "__main__":
    copies = save_jpg_copies_in_place(".", quality=90)
    print(f"Created {len(copies)} JPEG copies.")