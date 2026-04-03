#!/usr/bin/env python3
"""Generate the fixed CrossPoint benchmark corpus under a target SD root.

The output layout matches the benchmark runner's fixed paths:
  <sd_root>/bench/corpus/books/...
  <sd_root>/bench/corpus/library/...
  <sd_root>/bench/corpus/visual/...
  <sd_root>/bench/corpus/opds/...
"""

from __future__ import annotations

import argparse
import io
import json
import shutil
import textwrap
import zipfile
from pathlib import Path

try:
    from PIL import Image, ImageDraw, ImageFont
except ImportError as exc:
    raise SystemExit("Pillow is required: pip install pillow") from exc


FIXED_ZIP_TS = (2024, 1, 1, 0, 0, 0)
SCREEN_W = 480
SCREEN_H = 800
DEFAULT_SD_ROOT = Path("test/benchmark_sdcard")
FONT_CANDIDATES = (
    "/System/Library/Fonts/Supplemental/Arial Unicode.ttf",
    "/System/Library/Fonts/Supplemental/Arial.ttf",
    "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
    "/usr/share/fonts/TTF/DejaVuSans.ttf",
)


def get_font(size: int):
    for candidate in FONT_CANDIDATES:
        path = Path(candidate)
        if path.exists():
            return ImageFont.truetype(str(path), size)
    return ImageFont.load_default()


def ensure_dir(path: Path) -> Path:
    path.mkdir(parents=True, exist_ok=True)
    return path


def fixed_writestr(zf: zipfile.ZipFile, name: str, data: bytes | str, compress_type: int) -> None:
    info = zipfile.ZipInfo(name)
    info.date_time = FIXED_ZIP_TS
    info.compress_type = compress_type
    zf.writestr(info, data)


def paragraph(seed: int, words: int = 90) -> str:
    vocab = [
        "reader",
        "eink",
        "margin",
        "chapter",
        "benchmark",
        "ghosting",
        "latency",
        "battery",
        "firmware",
        "layout",
        "hyphenation",
        "rendering",
        "cache",
        "display",
        "library",
    ]
    out = []
    for i in range(words):
        out.append(vocab[(seed + i * 7) % len(vocab)])
    return " ".join(out).capitalize() + "."


def repeated_paragraphs(chapter_idx: int, count: int) -> str:
    blocks = []
    for i in range(count):
        blocks.append(f"<p>{paragraph(chapter_idx * 100 + i)}</p>")
    return "\n".join(blocks)


def long_unbroken_word(seed: int, repeats: int = 180) -> str:
    base = "benchmarkstress"
    return "".join(base[(i + seed) % len(base)] for i in range(repeats))


def image_bytes(mode: str, width: int, height: int, title: str) -> tuple[bytes, bytes]:
    font_big = get_font(28)
    font_small = get_font(18)

    cover = Image.new("L", (width, height), 255)
    draw = ImageDraw.Draw(cover)
    draw.rectangle((20, 20, width - 20, height - 20), outline=0, width=4)
    draw.text((40, 40), title, font=font_big, fill=0)
    draw.text((40, 85), mode.upper(), font=font_small, fill=64)

    if mode == "checkerboard":
        for y in range(0, height, 24):
            for x in range(0, width, 24):
                fill = 0 if ((x // 24) + (y // 24)) % 2 == 0 else 200
                draw.rectangle((x, y, x + 23, y + 23), fill=fill)
    elif mode == "gradient":
        for y in range(height):
            shade = int(255 * y / max(1, height - 1))
            draw.line((0, y, width, y), fill=shade)
    elif mode == "mixed":
        draw.rectangle((30, 140, width - 30, 320), fill=210, outline=0, width=3)
        draw.text((50, 170), "Text + image composition", font=font_small, fill=0)
        for i in range(6):
            draw.rectangle((50 + i * 55, 250, 85 + i * 55, 285), fill=(i % 4) * 64, outline=0)
    elif mode == "inverse":
        draw.rectangle((0, 0, width, height // 2), fill=0)
        draw.text((40, 60), "WHITE ON BLACK", font=font_big, fill=255)
        draw.text((40, height // 2 + 60), "BLACK ON WHITE", font=font_big, fill=0)
    elif mode == "icons":
        for row in range(5):
            for col in range(6):
                x = 40 + col * 65
                y = 150 + row * 65
                shade = [0, 96, 160, 224][(row + col) % 4]
                draw.rounded_rectangle((x, y, x + 44, y + 44), radius=8, fill=shade, outline=0, width=2)
    else:
        for i in range(8):
            draw.rectangle((40 + i * 45, 180, 75 + i * 45, 420), fill=(i % 4) * 85, outline=0)

    png_out = io.BytesIO()
    jpg_out = io.BytesIO()
    cover.save(png_out, format="PNG")
    cover.save(jpg_out, format="JPEG", quality=92)
    return png_out.getvalue(), jpg_out.getvalue()


def build_epub(out_path: Path, title: str, chapters: list[tuple[str, str]], images: dict[str, bytes] | None = None) -> None:
    ensure_dir(out_path.parent)
    images = images or {}

    manifest_items = [
        '<item id="ncx" href="toc.ncx" media-type="application/x-dtbncx+xml"/>',
        '<item id="nav" href="nav.xhtml" media-type="application/xhtml+xml" properties="nav"/>',
        '<item id="css" href="style.css" media-type="text/css"/>',
    ]
    spine_items = []
    nav_links = []
    toc_points = []
    for idx, (name, body) in enumerate(chapters, start=1):
        chapter_name = f"chapter-{idx:03d}.xhtml"
        manifest_items.append(
            f'<item id="chap{idx}" href="{chapter_name}" media-type="application/xhtml+xml"/>'
        )
        spine_items.append(f'<itemref idref="chap{idx}"/>')
        nav_links.append(f'<li><a href="{chapter_name}">{name}</a></li>')
        toc_points.append(
            f'<navPoint id="navPoint-{idx}" playOrder="{idx}"><navLabel><text>{name}</text></navLabel>'
            f'<content src="{chapter_name}"/></navPoint>'
        )

    for img_name in sorted(images):
        media_type = "image/png" if img_name.endswith(".png") else "image/jpeg"
        manifest_items.append(
            f'<item id="{img_name.replace(".", "-")}" href="images/{img_name}" media-type="{media_type}"/>'
        )

    content_opf = f"""<?xml version="1.0" encoding="UTF-8"?>
<package xmlns="http://www.idpf.org/2007/opf" unique-identifier="BookId" version="2.0">
  <metadata xmlns:dc="http://purl.org/dc/elements/1.1/">
    <dc:title>{title}</dc:title>
    <dc:creator>CrossPoint Bench</dc:creator>
    <dc:language>en</dc:language>
    <dc:identifier id="BookId">{title.lower().replace(" ", "-")}</dc:identifier>
  </metadata>
  <manifest>
    {"".join(manifest_items)}
  </manifest>
  <spine toc="ncx">
    {"".join(spine_items)}
  </spine>
</package>
"""

    toc_ncx = f"""<?xml version="1.0" encoding="UTF-8"?>
<ncx xmlns="http://www.daisy.org/z3986/2005/ncx/" version="2005-1">
  <head><meta name="dtb:uid" content="{title.lower().replace(' ', '-')}"/></head>
  <docTitle><text>{title}</text></docTitle>
  <navMap>{"".join(toc_points)}</navMap>
</ncx>
"""

    nav_xhtml = f"""<?xml version="1.0" encoding="UTF-8"?>
<html xmlns="http://www.w3.org/1999/xhtml">
  <head><title>{title}</title></head>
  <body><nav epub:type="toc" id="toc"><ol>{"".join(nav_links)}</ol></nav></body>
</html>
"""

    container_xml = """<?xml version="1.0" encoding="UTF-8"?>
<container version="1.0" xmlns="urn:oasis:names:tc:opendocument:xmlns:container">
  <rootfiles><rootfile full-path="content.opf" media-type="application/oebps-package+xml"/></rootfiles>
</container>
"""

    style_css = """
body { font-family: serif; line-height: 1.3; margin: 0.4em; }
h1 { font-size: 1.3em; margin-bottom: 0.4em; }
img { display: block; margin: 1em auto; max-width: 100%; }
p { margin: 0.4em 0; text-indent: 1.2em; }
.caption { font-size: 0.9em; text-align: center; margin-top: 0.4em; }
"""

    with zipfile.ZipFile(out_path, "w") as zf:
        fixed_writestr(zf, "mimetype", b"application/epub+zip", zipfile.ZIP_STORED)
        fixed_writestr(zf, "META-INF/container.xml", container_xml, zipfile.ZIP_DEFLATED)
        fixed_writestr(zf, "content.opf", content_opf, zipfile.ZIP_DEFLATED)
        fixed_writestr(zf, "toc.ncx", toc_ncx, zipfile.ZIP_DEFLATED)
        fixed_writestr(zf, "nav.xhtml", nav_xhtml, zipfile.ZIP_DEFLATED)
        fixed_writestr(zf, "style.css", style_css, zipfile.ZIP_DEFLATED)
        for idx, (name, body) in enumerate(chapters, start=1):
            chapter_doc = f"""<?xml version="1.0" encoding="UTF-8"?>
<html xmlns="http://www.w3.org/1999/xhtml">
  <head><title>{name}</title><link rel="stylesheet" type="text/css" href="style.css"/></head>
  <body><h1>{name}</h1>{body}</body>
</html>
"""
            fixed_writestr(zf, f"chapter-{idx:03d}.xhtml", chapter_doc, zipfile.ZIP_DEFLATED)
        for img_name, blob in sorted(images.items()):
            fixed_writestr(zf, f"images/{img_name}", blob, zipfile.ZIP_DEFLATED)


def visual_assets(visual_dir: Path) -> dict[str, Path]:
    ensure_dir(visual_dir)
    assets = {}
    patterns = {
        "black-text-white": "bars",
        "antialiased-text": "gradient",
        "bold-italics-mixed": "mixed",
        "grayscale-cover": "gradient",
        "checkerboard": "checkerboard",
        "inverse-pattern": "inverse",
        "mixed-text-image": "mixed",
        "ui-icon-heavy": "icons",
    }
    for stem, mode in patterns.items():
        png_bytes, jpg_bytes = image_bytes(mode, 420, 620, stem.replace("-", " ").title())
        png_path = visual_dir / f"{stem}.png"
        jpg_path = visual_dir / f"{stem}.jpg"
        png_path.write_bytes(png_bytes)
        jpg_path.write_bytes(jpg_bytes)
        assets[f"{stem}.png"] = png_path
        assets[f"{stem}.jpg"] = jpg_path
    return assets


def write_text_file(path: Path, paragraphs_count: int) -> None:
    ensure_dir(path.parent)
    lines = [paragraph(i, 100) for i in range(paragraphs_count)]
    path.write_text("\n\n".join(lines), encoding="utf-8")


def build_books(books_dir: Path, visual_dir: Path) -> dict[str, str]:
    ensure_dir(books_dir)
    assets = visual_assets(visual_dir)

    small_text = [
        ("Warmup", repeated_paragraphs(1, 10)),
        ("Second Wind", repeated_paragraphs(2, 10)),
        ("Third Pass", repeated_paragraphs(3, 10)),
    ]
    build_epub(books_dir / "small-text.epub", "Small Text Bench", small_text)

    large_text = [(f"Chapter {idx}", repeated_paragraphs(idx, 38)) for idx in range(1, 15)]
    build_epub(books_dir / "large-text.epub", "Large Text Bench", large_text)

    image_heavy_images = {}
    image_heavy_chapters = []
    for idx in range(1, 26):
        img_name = f"heavy-{idx:03d}.jpg"
        _, jpg_bytes = image_bytes("checkerboard" if idx % 2 else "gradient", 700, 960, f"Image {idx}")
        image_heavy_images[img_name] = jpg_bytes
        image_heavy_chapters.append(
            (
                f"Plate {idx}",
                f'<img src="images/{img_name}" alt="Plate {idx}"/><p class="caption">Image-heavy benchmark page {idx}.</p>',
            )
        )
    build_epub(books_dir / "image-heavy.epub", "Image Heavy Bench", image_heavy_chapters, image_heavy_images)

    mixed_images = {}
    mixed_chapters = []
    for idx in range(1, 61):
        if idx % 2 == 0:
            img_name = f"mixed-{idx:03d}.png"
            png_bytes, _ = image_bytes("mixed" if idx % 4 else "icons", 680, 900, f"Mixed {idx}")
            mixed_images[img_name] = png_bytes
            body = (
                f'<p>{paragraph(idx, 60)}</p><img src="images/{img_name}" alt="Mixed {idx}"/>'
                f'<p class="caption">Alternating mixed page {idx}.</p>'
            )
        else:
            body = repeated_paragraphs(idx, 16)
        mixed_chapters.append((f"Mixed {idx}", body))
    build_epub(books_dir / "mixed-pages.epub", "Mixed Pages Bench", mixed_chapters, mixed_images)

    worst_case = []
    for idx in range(1, 7):
        body = (
            f"<p>{long_unbroken_word(idx)}</p>"
            f"<p>{paragraph(idx, 120)}</p>"
            "<p><span><em><strong>Deep nesting stress</strong></em></span></p>"
        )
        worst_case.append((f"Stress {idx}", body))
    build_epub(books_dir / "worst-case.epub", "Worst Case Bench", worst_case)

    write_text_file(books_dir / "large-text.txt", 220)
    return {name: str(path.relative_to(books_dir.parent.parent.parent)) for name, path in assets.items()}


def build_library_tree(sd_root: Path, books_dir: Path, library_dir: Path) -> None:
    ensure_dir(library_dir)
    sample_epub = books_dir / "small-text.epub"
    sample_txt = books_dir / "large-text.txt"
    for shelf in range(1, 13):
        shelf_dir = ensure_dir(library_dir / f"Shelf-{shelf:02d}")
        for slot in range(1, 21):
            if slot % 5 == 0:
                shutil.copy2(sample_epub, shelf_dir / f"Book-{shelf:02d}-{slot:02d}.epub")
            elif slot % 3 == 0:
                shutil.copy2(sample_txt, shelf_dir / f"Notes-{shelf:02d}-{slot:02d}.txt")
            else:
                (shelf_dir / f"Stub-{shelf:02d}-{slot:02d}.txt").write_text(
                    f"Library entry {shelf}-{slot}\n", encoding="utf-8"
                )
    nested = ensure_dir(library_dir / "Deep" / "Nested" / "Folder")
    for idx in range(1, 31):
        (nested / f"Deep-{idx:02d}.txt").write_text(f"Deep folder item {idx}\n", encoding="utf-8")


def build_opds_feed(opds_dir: Path) -> None:
    ensure_dir(opds_dir)
    feed = textwrap.dedent(
        """\
        <?xml version="1.0" encoding="utf-8"?>
        <feed xmlns="http://www.w3.org/2005/Atom" xmlns:opds="http://opds-spec.org/2010/catalog">
          <title>CrossPoint Bench Feed</title>
          <id>crosspoint-bench-feed</id>
          <updated>2024-01-01T00:00:00Z</updated>
          <entry>
            <title>Large Text Bench</title>
            <id>large-text</id>
            <link href="../books/large-text.epub" rel="http://opds-spec.org/acquisition" type="application/epub+zip"/>
          </entry>
          <entry>
            <title>Image Heavy Bench</title>
            <id>image-heavy</id>
            <link href="../books/image-heavy.epub" rel="http://opds-spec.org/acquisition" type="application/epub+zip"/>
          </entry>
        </feed>
        """
    )
    (opds_dir / "feed.xml").write_text(feed, encoding="utf-8")


def build_manifest(corpus_root: Path, visual_rel: dict[str, str]) -> None:
    manifest = {
        "version": 1,
        "books": {
            "small_text_epub": "bench/corpus/books/small-text.epub",
            "large_text_epub": "bench/corpus/books/large-text.epub",
            "image_heavy_epub": "bench/corpus/books/image-heavy.epub",
            "mixed_pages_epub": "bench/corpus/books/mixed-pages.epub",
            "worst_case_epub": "bench/corpus/books/worst-case.epub",
            "large_text_txt": "bench/corpus/books/large-text.txt",
        },
        "library_root": "bench/corpus/library",
        "opds_feed": "bench/corpus/opds/feed.xml",
        "visual_assets": visual_rel,
    }
    (corpus_root / "manifest.json").write_text(json.dumps(manifest, indent=2, sort_keys=True) + "\n", encoding="utf-8")


def main() -> None:
    parser = argparse.ArgumentParser(description="Generate the fixed CrossPoint benchmark corpus.")
    parser.add_argument(
        "--sd-root",
        type=Path,
        default=DEFAULT_SD_ROOT,
        help="Target SD root. The script writes bench/corpus under this directory.",
    )
    parser.add_argument(
        "--clean",
        action="store_true",
        help="Remove the existing bench/corpus tree before regenerating it.",
    )
    args = parser.parse_args()

    sd_root = args.sd_root.resolve()
    corpus_root = sd_root / "bench" / "corpus"
    books_dir = corpus_root / "books"
    library_dir = corpus_root / "library"
    visual_dir = corpus_root / "visual"
    opds_dir = corpus_root / "opds"

    if args.clean and corpus_root.exists():
        shutil.rmtree(corpus_root)

    ensure_dir(corpus_root)
    visual_rel = build_books(books_dir, visual_dir)
    build_library_tree(sd_root, books_dir, library_dir)
    build_opds_feed(opds_dir)
    build_manifest(corpus_root, visual_rel)

    print(f"Benchmark corpus generated under: {sd_root}")
    print(f"Corpus manifest: {corpus_root / 'manifest.json'}")


if __name__ == "__main__":
    main()
