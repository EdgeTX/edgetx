#!/usr/bin/env python3
"""
Convert SVG files to PNG icons for different screen resolutions.
Manages conversion, validation, and incremental builds with CSV tracking.
"""

import sys
import csv
import logging
import shutil
import subprocess
import time
import argparse
import hashlib
import importlib.util
import re
from pathlib import Path
from typing import Tuple, Optional, List, Dict, Set


def check_dependencies():
    """Check if required Python packages are installed."""
    missing = []
    
    if importlib.util.find_spec('PIL') is None:
        missing.append('pillow')
    
    if importlib.util.find_spec('rich') is None:
        missing.append('rich')
    
    if missing:
        print("Error: Missing required packages:", file=sys.stderr)
        for pkg in missing:
            print(f"  - {pkg}", file=sys.stderr)
        print(file=sys.stderr)
        
        if shutil.which('uv'):
            print(f"Install with: uv pip install {' '.join(missing)}", file=sys.stderr)
        else:
            print(f"Install with: pip install {' '.join(missing)}", file=sys.stderr)
        
        sys.exit(1)


# Check dependencies before importing external packages
check_dependencies()

from PIL import Image  # noqa: E402
from rich.progress import Progress, SpinnerColumn, BarColumn, TextColumn, TaskProgressColumn  # noqa: E402
from rich.logging import RichHandler  # noqa: E402
from rich.console import Console  # noqa: E402


# Set up logging and console
logger = logging.getLogger("convert-gfx")
console = Console(highlight=False)

# Configuration
SCRIPT_DIR = Path(__file__).parent.resolve()
BASE_DIR = SCRIPT_DIR.parent / "radio" / "src" / "bitmaps"
SRC_DIR = BASE_DIR / "img-src"
SRC_LIST = SCRIPT_DIR / "convert-gfx-list.csv"

RESOLUTIONS = {
    "320x240": 0.8,
    "480x272": 1.0,
    "800x480": 1.375,
    "1280x720": 2.0625,
}

# Menu and page icons and the close button, where they are not drawn at the
# scale of the resolution
ICON_SCALES = {
    "1280x720": 2.4,
}

# The committed PNGs are rendered with this exact rsvg-convert version (the
# librsvg2-bin package in the Ubuntu 22.04 "jammy" based edgetx-dev image).
# Other librsvg versions anti-alias edges slightly differently, which would
# change PNGs whose SVG source did not change.
RSVG_CONVERT_VERSION = "2.52.5"


def get_png_dimensions(png_path: Path) -> Optional[Tuple[int, int]]:
    """Extract PNG dimensions using PIL."""
    try:
        if not png_path.exists():
            return None
        img = Image.open(png_path)
        return img.size
    except Exception:
        return None


CSV_FIELDS = ["file", "width", "height", "hash"]


def input_hash(svg_path: Path, width: int, height: int, renderer: str) -> str:
    """Hash everything that determines a file's rendered PNGs.

    Covers the SVG content (line endings normalised, so a CRLF checkout
    hashes the same), the base size from the CSV and the renderer (engine and
    version). Stored in the CSV after rendering, so --update can tell which
    PNGs are stale on any machine, unlike file modification times.
    """
    h = hashlib.sha256(svg_path.read_bytes().replace(b"\r\n", b"\n"))
    h.update(f"\0{width}x{height}\0{renderer}".encode())
    return h.hexdigest()[:16]


def round_divide(value: int, scale: float) -> int:
    """Round division: value / scale rounded to nearest integer."""
    if scale == 0:
        return 0
    return round(value / scale)


def check_command(cmd: str, instructions: Dict[str, str]) -> bool:
    """Check if a command is available in PATH."""
    if shutil.which(cmd) is None:
        print(f"Error: {cmd} is not installed or not in PATH")
        print(f"Please install {cmd} to use this script")
        print()
        for key, val in instructions.items():
            print(f"{key}: {val}")
        return False
    return True


def get_engine_version(engine: str) -> Optional[str]:
    """Return the version reported by the conversion engine, or None."""
    try:
        result = subprocess.run(
            [engine, "--version"], check=True, capture_output=True, text=True
        )
    except (subprocess.CalledProcessError, OSError):
        return None
    match = re.search(r"(\d+(?:\.\d+)+)", result.stdout + result.stderr)
    return match.group(1) if match else None


def check_engine_version(engine: str, force: bool, dry_run: bool) -> bool:
    """Make sure the engine renders the same output as the committed PNGs.

    Returns False if conversion should not go ahead.
    """
    if engine == "resvg":
        console.print(
            "[yellow]Warning: the committed PNGs are rendered with rsvg-convert; "
            "resvg output will differ. Use --resvg for testing only.[/yellow]"
        )
        return True

    found = get_engine_version(engine)
    if found == RSVG_CONVERT_VERSION:
        return True

    msg = (
        f"rsvg-convert {found or '(unknown version)'} found, but the committed "
        f"PNGs are rendered with rsvg-convert {RSVG_CONVERT_VERSION}.\n"
        "Other versions anti-alias edges differently and change PNGs whose SVG "
        "did not change.\n"
        "Run this tool in the edgetx-dev container (ghcr.io/edgetx/edgetx-dev), "
        "or pass --force to convert anyway (do not commit unrelated PNG changes)."
    )
    if force or dry_run:
        console.print(f"[yellow]Warning: {msg}[/yellow]")
        return True
    console.print(f"[red]Error: {msg}[/red]")
    return False


def scale_dimension(value: int, scale: float, even_size: bool) -> int:
    n = round(value * scale)
    """Ensure icons for buttons have even size"""
    if even_size:
        n += n % 2
    return n


def get_file_scale(resolution: str, file_name: str) -> float:
    """Return the scale of one file at a supported resolution."""
    if file_name.startswith("mask_icon_") or file_name == "mask_ui_btn_close":
        return ICON_SCALES.get(resolution, RESOLUTIONS[resolution])
    return RESOLUTIONS[resolution]


def format_duration(seconds: float) -> str:
    """Format duration in seconds to human-readable string.
    
    Returns:
        String like "450ms", "2.3s", or "1m 23s"
    """
    if seconds < 1.0:
        return f"{int(seconds * 1000)}ms"
    elif seconds < 60:
        return f"{seconds:.1f}s"
    else:
        minutes = int(seconds // 60)
        secs = int(seconds % 60)
        return f"{minutes}m {secs}s"


def read_csv_entries() -> Dict[str, Tuple[str, str]]:
    """Read CSV file and return dict of filename -> (width, height).
    
    Returns:
        Dictionary mapping filename to (width, height) tuple
    """
    entries = {}
    if not SRC_LIST.exists():
        return entries
    
    try:
        with open(SRC_LIST, "r") as f:
            reader = csv.DictReader(f)
            for row in reader:
                file_name = row.get("file", "").strip()
                width = row.get("width", "").strip()
                height = row.get("height", "").strip()
                if file_name:
                    entries[file_name] = (width, height)
    except Exception as e:
        console.print(f"[red]Error reading CSV: {e}[/red]")
    
    return entries


def run_conversion(
    engine: str,
    width: int,
    height: int,
    input_file: Path,
    output_file: Path,
    dry_run: bool = False,
) -> bool:
    """Run SVG to PNG conversion using rsvg-convert or resvg."""
    if dry_run:
        return True
    
    output_file.parent.mkdir(parents=True, exist_ok=True)

    try:
        if engine == "resvg":
            subprocess.run(
                ["resvg", "--width", str(width), "--height", str(height),
                 str(input_file), str(output_file)],
                check=True,
                capture_output=True,
                text=True,
            )
        else:  # rsvg-convert
            subprocess.run(
                ["rsvg-convert", "--width", str(width), "--height", str(height),
                 "--output", str(output_file), str(input_file)],
                check=True,
                capture_output=True,
                text=True,
            )
        return True
    except subprocess.CalledProcessError as e:
        error_msg = e.stderr.strip() if e.stderr else str(e)
        console.print(f"  [red]Error converting {input_file.name}: {error_msg}[/red]")
        return False
    except Exception as e:
        console.print(f"  [red]Unexpected error converting {input_file.name}: {e}[/red]")
        return False


def update_src_list_csv(verbose: bool = False) -> int:
    """Regenerate convert-gfx-list.csv from existing PNGs and SVGs.
    
    Preserves existing hashes; new entries get an empty hash, so the next
    `make --update` renders them.
    Derives dimensions from existing PNGs (prefers 480x272 base resolution).
    Maintains alphabetical sort order.
    """
    start_time = time.time()
    
    if not SRC_DIR.exists():
        print(f"Error: SVG source directory not found: {SRC_DIR}")
        return 1

    print(f"Scanning SVG files in {SRC_DIR}...")
    print(f"CSV output: {SRC_LIST}")
    print()

    # Load existing CSV to preserve hashes
    existing_hashes: Dict[str, str] = {}
    if SRC_LIST.exists():
        try:
            with open(SRC_LIST, "r") as f:
                reader = csv.DictReader(f)
                for row in reader:
                    file_name = row.get("file", "").strip()
                    file_hash = row.get("hash", "").strip()
                    if file_name and file_hash:
                        existing_hashes[file_name] = file_hash
        except Exception as e:
            print(f"Warning: Could not read existing CSV: {e}")

    # Collect SVG files first
    svg_paths = sorted(SRC_DIR.glob("**/*.svg"))

    # Scan all SVGs with progress bar
    rows = []
    with Progress(
        SpinnerColumn(),
        TextColumn("[progress.description]{task.description}"),
        BarColumn(),
        TaskProgressColumn(),
        transient=False,
    ) as progress:
        task = progress.add_task(
            "Scanning SVGs...",
            total=len(svg_paths),
        )

        for svg_path in svg_paths:
            rel_path = svg_path.relative_to(SRC_DIR)
            file_name = str(rel_path.with_suffix(""))
            png_name = f"{file_name}.png"

            # Try to get dimensions from existing PNGs (prefer 480x272 base resolution)
            width = ""
            height = ""

            png_480 = BASE_DIR / "480x272" / png_name
            png_320 = BASE_DIR / "320x240" / png_name
            png_800 = BASE_DIR / "800x480" / png_name

            dim_480 = get_png_dimensions(png_480)
            if dim_480:
                width, height = dim_480
            else:
                dim_320 = get_png_dimensions(png_320)
                if dim_320:
                    w, h = dim_320
                    width = round_divide(w, 0.8)
                    height = round_divide(h, 0.8)
                else:
                    dim_800 = get_png_dimensions(png_800)
                    if dim_800:
                        w, h = dim_800
                        width = round_divide(w, 1.375)
                        height = round_divide(h, 1.375)

            rows.append({
                "file": file_name,
                "width": str(width) if width else "",
                "height": str(height) if height else "",
                "hash": existing_hashes.get(file_name, ""),
            })

            progress.update(task, advance=1)

    # Write sorted CSV
    try:
        with open(SRC_LIST, "w", newline="") as f:
            writer = csv.DictWriter(f, fieldnames=CSV_FIELDS, lineterminator="\n")
            writer.writeheader()
            writer.writerows(rows)
    except Exception as e:
        print(f"Error writing CSV: {e}")
        return 1

    total_svg = len(rows)
    elapsed = time.time() - start_time
    print()
    print(f"Total SVG files processed: {total_svg}")
    console.print(f"[green]CSV updated: {SRC_LIST}[/green] [cyan]({format_duration(elapsed)})[/cyan]")
    return 0


def validate_svg(verbose: bool = False) -> int:
    """Validate that SVG files match CSV entries."""
    if not SRC_LIST.exists():
        print(f"Error: CSV files list not found: {SRC_LIST}")
        return 1
    if not SRC_DIR.exists():
        print(f"Error: SVG source directory not found: {SRC_DIR}")
        return 1

    print("Validating SVG source files")
    print("---------------------------")
    print()

    has_errors = False

    # Part 0: Check CSV for missing dimensions
    print("Checking CSV for missing dimensions...")
    missing_dimensions = 0
    csv_entries = read_csv_entries()
    
    if not csv_entries:
        console.print("[red]Error: Could not read CSV or CSV is empty[/red]")
        return 1
    
    for file_name, (width, height) in csv_entries.items():
        if not width or not height:
            console.print(
                f"  [red]CSV entry missing dimensions: {file_name} "
                f"(width: '{width}', height: '{height}')[/red]"
            )
            has_errors = True
            missing_dimensions += 1

    if missing_dimensions > 0:
        print(f"  Total entries with missing dimensions: {missing_dimensions}")
    else:
        console.print("  [green]All CSV entries have dimensions[/green]")

    # Part 1: Check CSV entries against SVG directory
    print()
    print("Comparing CSV files list with SVG directory...")
    missing_in_dir = 0
    found_in_dir = 0

    for file_name in sorted(csv_entries.keys()):
        svg_path = SRC_DIR / f"{file_name}.svg"
        if not svg_path.exists():
            console.print(f"  [red]CSV entry missing SVG file: {file_name}.svg[/red]")
            has_errors = True
            missing_in_dir += 1
        else:
            found_in_dir += 1

    print(f"  CSV entries - Found: {found_in_dir}, Missing in SVG dir: {missing_in_dir}")

    # Part 2: Check SVG directory against CSV
    print()
    print("Comparing SVG directory with CSV files list...")

    svg_files = {p.stem for p in SRC_DIR.glob("**/*.svg")}
    csv_files = set(csv_entries.keys())
    missing_in_csv = svg_files - csv_files

    for file_name in sorted(missing_in_csv):
        console.print(f"  [red]SVG file missing in CSV list: {file_name}.svg[/red]")
        has_errors = True

    total_svg = len(svg_files)
    print(f"  SVG files - Total: {total_svg}, Missing in CSV: {len(missing_in_csv)}")

    print()
    if not has_errors and len(missing_in_csv) == 0:
        console.print("[green]SVG source files validation passed: All files match[/green]")
        return 0
    else:
        console.print("[red]SVG source files validation failed[/red]")
        return 1


def validate_png(verbose: bool = False) -> int:
    """Validate that PNG files exist for all CSV entries."""
    if not SRC_LIST.exists():
        print(f"Error: CSV files list not found: {SRC_LIST}")
        return 1
    if not SRC_DIR.exists():
        print(f"Error: SVG source directory not found: {SRC_DIR}")
        return 1

    print("Validating PNG files")
    print("--------------------")

    has_errors = False

    # Read CSV - only include entries with valid dimensions
    csv_entries = {name: dims for name, dims in read_csv_entries().items() 
                   if dims[0] and dims[1]}
    
    if not csv_entries:
        console.print("[red]Error: No valid entries found in CSV[/red]")
        return 1

    for resolution in RESOLUTIONS:
        print()
        print(f"Checking resolution: {resolution}")
        out_dir = BASE_DIR / resolution

        if not out_dir.exists():
            print(f"  Warning: Output directory not found: {out_dir}")
            has_errors = True
            continue

        missing_count = 0
        found_count = 0

        for file_name in csv_entries:
            png_path = out_dir / f"{file_name}.png"
            if not png_path.exists():
                console.print(f"  [red]Missing PNG: {file_name}.png[/red]")
                has_errors = True
                missing_count += 1
            else:
                found_count += 1

        print(f"  Found: {found_count}, Missing: {missing_count}")

    # Check for orphaned PNGs across all resolutions
    print()
    print("Checking for orphaned PNG files...")
    orphaned = find_orphaned_pngs()
    total_orphaned = sum(len(files) for files in orphaned.values())
    
    if total_orphaned > 0:
        for resolution, files in orphaned.items():
            if files:
                console.print(f"[red]{resolution}: {len(files)} orphaned PNG file(s)[/red]")
                for filename in sorted(files):
                    console.print(f"  [red]Orphaned PNG: {filename}.png[/red]")
                has_errors = True
    else:
        console.print("  [green]No orphaned PNG files found[/green]")

    print()
    if not has_errors:
        console.print("[green]PNG validation passed: All PNG files valid[/green]")
        return 0
    else:
        console.print("[red]PNG validation failed: See errors above[/red]")
        return 1


def validate_all(verbose: bool = False) -> int:
    """Validate SVG and PNG files with interleaved per-file results."""
    start_time = time.time()
    
    if not SRC_LIST.exists():
        print(f"Error: CSV files list not found: {SRC_LIST}")
        return 1
    if not SRC_DIR.exists():
        print(f"Error: SVG source directory not found: {SRC_DIR}")
        return 1

    print("Validating SVG and PNG files")
    print("----------------------------")
    print()

    has_errors = False

    # Part 0: Check CSV for missing dimensions
    print("Checking CSV for missing dimensions...")
    missing_dimensions = 0
    csv_entries = read_csv_entries()
    
    if not csv_entries:
        console.print("[red]Error: Could not read CSV or CSV is empty[/red]")
        return 1
    
    for file_name, (width, height) in csv_entries.items():
        if not width or not height:
            console.print(
                f"  [red]CSV entry missing dimensions: {file_name} "
                f"(width: '{width}', height: '{height}')[/red]"
            )
            has_errors = True
            missing_dimensions += 1
    
    if missing_dimensions > 0:
        print(f"  Total entries with missing dimensions: {missing_dimensions}")
    else:
        console.print("  [green]All CSV entries have dimensions[/green]")

    # Part 1: Check SVG/PNG for each file
    print()
    print("Validating each file across SVG and PNG...")
    svg_files = {p.stem for p in SRC_DIR.glob("**/*.svg")}
    csv_files = set(csv_entries.keys())
    all_files = sorted(svg_files | csv_files)

    svg_found = 0
    svg_missing = 0
    svg_unreferenced = 0
    png_missing_by_res = {res: 0 for res in RESOLUTIONS}
    png_found_by_res = {res: 0 for res in RESOLUTIONS}

    with Progress(
        SpinnerColumn(),
        TextColumn("[progress.description]{task.description}"),
        BarColumn(),
        TaskProgressColumn(),
        transient=False,
    ) as progress:
        task = progress.add_task(
            "Validating files...",
            total=len(all_files),
        )

        for file_name in all_files:
            # Check SVG
            svg_path = SRC_DIR / f"{file_name}.svg"
            in_csv = file_name in csv_entries
            svg_exists = svg_path.exists()

            if not svg_exists and in_csv:
                progress.print(f"  [red]SVG missing: {file_name}.svg (in CSV but not on disk)[/red]")
                has_errors = True
                svg_missing += 1
            elif svg_exists and not in_csv:
                progress.print(f"  [red]SVG unreferenced: {file_name}.svg (on disk but not in CSV)[/red]")
                svg_unreferenced += 1
            elif svg_exists and in_csv:
                svg_found += 1

            # Check PNG for each resolution (only if in CSV with dimensions)
            if in_csv:
                width, height = csv_entries[file_name]
                if width and height:
                    all_missing = True
                    for resolution in RESOLUTIONS:
                        out_dir = BASE_DIR / resolution
                        png_path = out_dir / f"{file_name}.png"
                        if png_path.exists():
                            all_missing = False
                            png_found_by_res[resolution] += 1
                        else:
                            png_missing_by_res[resolution] += 1

                    if all_missing:
                        progress.print(f"  [red]PNG missing in all resolutions: {file_name}.png[/red]")
                        has_errors = True

            progress.update(task, advance=1)

    # Part 2: Check for orphaned PNGs (on disk but not in SVG/CSV)
    print()
    print("Checking for orphaned PNG files...")
    orphaned = find_orphaned_pngs()
    total_orphaned = sum(len(files) for files in orphaned.values())
    
    if total_orphaned > 0:
        for resolution, files in orphaned.items():
            if files:
                console.print(f"[red]{resolution}: {len(files)} orphaned PNG file(s)[/red]")
                for filename in sorted(files):
                    console.print(f"  [red]Orphaned PNG: {filename}.png[/red]")
                has_errors = True
    else:
        console.print("  [green]No orphaned PNG files found[/green]")

    elapsed = time.time() - start_time
    print()
    print(f"SVG validation - Found: {svg_found}, Missing: {svg_missing}, Unreferenced: {svg_unreferenced}")
    for resolution in RESOLUTIONS:
        found = png_found_by_res[resolution]
        missing = png_missing_by_res[resolution]
        total = found + missing
        if total > 0:
            print(f"PNG validation - {resolution}: Found: {found}/{total}, Missing: {missing}")
    if total_orphaned > 0:
        print(f"Orphaned PNG files - Total: {total_orphaned}")

    print()
    if not has_errors and svg_unreferenced == 0:
        console.print(f"[green]All validations passed[/green] [cyan]({format_duration(elapsed)})[/cyan]")
        return 0
    elif (svg_unreferenced > 0 or total_orphaned > 0) and not has_errors:
        console.print(f"[red]Validation complete: {svg_unreferenced} unreferenced SVG file(s) and {total_orphaned} orphaned PNG file(s) found[/red] [cyan]({format_duration(elapsed)})[/cyan]")
        return 1
    else:
        console.print(f"[red]Validation failed: See errors above[/red] [cyan]({format_duration(elapsed)})[/cyan]")
        return 1


def find_orphaned_pngs() -> Dict[str, List[str]]:
    """Find PNG files that don't have corresponding SVG sources.
    
    Returns:
        Dictionary mapping resolution -> list of orphaned PNG filenames
    """
    orphaned: Dict[str, List[str]] = {res: [] for res in RESOLUTIONS}
    
    # Get all SVG basenames from source directory
    svg_files = {f.stem for f in SRC_DIR.glob("*.svg")}
    
    # Check each resolution for PNGs without SVG sources
    for resolution in RESOLUTIONS:
        dest_dir = BASE_DIR / resolution
        if not dest_dir.exists():
            continue
            
        for png_file in dest_dir.glob("*.png"):
            basename = png_file.stem
            if basename not in svg_files:
                orphaned[resolution].append(basename)
    
    return orphaned


def find_unreferenced_svgs() -> List[str]:
    """Find SVG files that aren't referenced in the CSV.
    
    Returns:
        List of unreferenced SVG filenames (without .svg extension)
    """
    # Get all SVG files from source directory
    svg_files = {f.stem for f in SRC_DIR.glob("**/*.svg")}
    
    # Get all files referenced in CSV
    csv_entries = read_csv_entries()
    csv_files = set(csv_entries.keys())
    
    # Return SVGs not in CSV
    unreferenced = svg_files - csv_files
    return sorted(unreferenced)


def cleanup_orphaned_pngs(dry_run: bool = False, verbose: bool = False, include_svg: bool = False) -> int:
    """Remove orphaned PNG files and optionally unreferenced SVG files.
    
    Args:
        dry_run: If True, only show what would be deleted without actually deleting
        verbose: Show detailed output
        include_svg: If True, also remove SVG files not referenced in CSV
    """
    start_time = time.time()
    orphaned_pngs = find_orphaned_pngs()
    unreferenced_svgs = find_unreferenced_svgs() if include_svg else []
    
    total_orphaned_pngs = sum(len(files) for files in orphaned_pngs.values())
    total_unreferenced_svgs = len(unreferenced_svgs)
    total_files = total_orphaned_pngs + total_unreferenced_svgs
    
    if total_files == 0:
        console.print("[green]No orphaned files found[/green]")
        return 0
    
    mode_str = "[DRY RUN] " if dry_run else ""
    
    # Show PNG orphans
    if total_orphaned_pngs > 0:
        console.print(f"\n{mode_str}Found {total_orphaned_pngs} orphaned PNG file(s):")
    
    deleted_count = 0
    
    # Delete orphaned PNGs
    for resolution, files in orphaned_pngs.items():
        if not files:
            continue
            
        console.print(f"\n{resolution}: {len(files)} file(s)")
        dest_dir = BASE_DIR / resolution
        
        for filename in sorted(files):
            png_path = dest_dir / f"{filename}.png"
            if verbose or dry_run:
                action = "Would delete" if dry_run else "Deleting"
                console.print(f"  {action}: {filename}.png")
            
            if not dry_run:
                try:
                    png_path.unlink()
                    deleted_count += 1
                except Exception as e:
                    console.print(f"  [red]Error deleting {filename}.png: {e}[/red]")
            else:
                deleted_count += 1
    
    # Delete unreferenced SVGs
    if include_svg and total_unreferenced_svgs > 0:
        console.print(f"\n{mode_str}Found {total_unreferenced_svgs} unreferenced SVG file(s):")
        
        for filename in unreferenced_svgs:
            svg_path = SRC_DIR / f"{filename}.svg"
            if verbose or dry_run:
                action = "Would delete" if dry_run else "Deleting"
                console.print(f"  {action}: {filename}.svg")
            
            if not dry_run:
                try:
                    svg_path.unlink()
                    deleted_count += 1
                except Exception as e:
                    console.print(f"  [red]Error deleting {filename}.svg: {e}[/red]")
            else:
                deleted_count += 1
    
    elapsed = time.time() - start_time
    print()
    if dry_run:
        console.print(f"[yellow]Dry run complete: {deleted_count} file(s) would be deleted[/yellow] [cyan]({format_duration(elapsed)})[/cyan]")
    else:
        console.print(f"[green]Cleanup complete: {deleted_count} file(s) deleted[/green] [cyan]({format_duration(elapsed)})[/cyan]")
    
    return 0


def process_resolution(
    resolution: str,
    engine: str,
    renderer: str,
    update_mode: bool,
    failed: Set[str],
    verbose: bool = False,
    dry_run: bool = False,
) -> int:
    """Generate PNGs for a specific resolution.

    Names of files that could not be rendered are added to `failed`.
    """
    start_time = time.time()
    
    if not SRC_LIST.exists():
        print(f"Error: CSV files list not found: {SRC_LIST}")
        return 1
    if not SRC_DIR.exists():
        print(f"Error: SVG source directory not found: {SRC_DIR}")
        return 1

    scale = RESOLUTIONS.get(resolution)
    if scale is None:
        print(f"Error: Unsupported resolution '{resolution}'")
        print(f"Supported resolutions: {', '.join(RESOLUTIONS.keys())}")
        return 1

    print(f"Generating icons for resolution: {resolution} (scale: {scale}x)")

    out_dir = BASE_DIR / resolution
    if not out_dir.exists():
        print(f"Error: Output directory not found: {out_dir}")
        return 1

    mode_msg = (
        "Converting SVG files to PNG using {} (update mode - only changed files)"
        if update_mode
        else "Converting SVG files to PNG using {}"
    )
    print(mode_msg.format(engine))

    has_errors = False
    processed_count = 0
    skipped_count = 0

    # First pass: read CSV entries and validate
    csv_rows = []
    try:
        with open(SRC_LIST, "r") as f:
            reader = csv.DictReader(f)
            for row in reader:
                file_name = row.get("file", "").strip()
                width_str = row.get("width", "").strip()
                height_str = row.get("height", "").strip()
                csv_hash = row.get("hash", "").strip()

                if not file_name:
                    continue

                if not width_str or not height_str:
                    console.print(
                        f"  [red]Error: Skipping {file_name}.svg - "
                        f"missing dimension(s) (width: '{width_str}', height: '{height_str}')[/red]"
                    )
                    has_errors = True
                    failed.add(file_name)
                    continue

                try:
                    width = int(width_str)
                    height = int(height_str)
                except ValueError:
                    console.print(
                        f"  [red]Error: Invalid dimensions for {file_name}: "
                        f"'{width_str}x{height_str}'[/red]"
                    )
                    has_errors = True
                    failed.add(file_name)
                    continue

                csv_rows.append({
                    "file_name": file_name,
                    "width": width,
                    "height": height,
                    "csv_hash": csv_hash,
                })
    except Exception as e:
        print(f"Error reading CSV: {e}")
        return 1

    # Second pass: process files with progress bar
    with Progress(
        SpinnerColumn(),
        TextColumn("[progress.description]{task.description}"),
        BarColumn(),
        TaskProgressColumn(),
        TextColumn("[cyan]{task.fields[status]}"),
        transient=False,
    ) as progress:
        task = progress.add_task(
            "Converting...",
            total=len(csv_rows),
            status="",
        )

        for row in csv_rows:
            file_name = row["file_name"]
            width = row["width"]
            height = row["height"]
            csv_hash = row["csv_hash"]

            even_size = False
            if file_name[:11] == "mask_ui_btn" and scale < 1.0:
                even_size = True

            svg_path = SRC_DIR / f"{file_name}.svg"
            png_path = out_dir / f"{file_name}.png"
            file_scale = get_file_scale(resolution, file_name)
            scaled_width = scale_dimension(width, file_scale, even_size)
            scaled_height = scale_dimension(height, file_scale, even_size)

            should_process = True
            status_msg = ""

            if update_mode:
                if not svg_path.exists():
                    progress.print(
                        f"  [red]Error: SVG file not found: {file_name}.svg[/red]"
                    )
                    has_errors = True
                    failed.add(file_name)
                    progress.update(task, advance=1)
                    continue

                if not png_path.exists():
                    status_msg = f"Adding {file_name}"
                    if verbose:
                        logger.debug(f"Adding new: {file_name}.svg (PNG missing for {resolution})")
                elif not csv_hash:
                    status_msg = f"Adding {file_name} (no hash)"
                    if verbose:
                        logger.debug(f"Adding new: {file_name}.svg (no hash in CSV)")
                elif input_hash(svg_path, width, height, renderer) != csv_hash:
                    status_msg = f"Updating {file_name}"
                    if verbose:
                        logger.debug(f"Updating: {file_name}.svg (SVG, size or renderer changed)")
                else:
                    skipped_count += 1
                    should_process = False

            if should_process:
                if run_conversion(engine, scaled_width, scaled_height, svg_path, png_path, dry_run):
                    processed_count += 1
                    status_msg = f"✓ {file_name}"
                    if verbose:
                        action = "Would convert" if dry_run else "Converted"
                        logger.debug(f"{action}: {file_name}.svg")
                else:
                    has_errors = True
                    failed.add(file_name)
                    status_msg = f"✗ {file_name}"
                    if verbose:
                        logger.error(f"Failed to convert: {file_name}.svg")

            progress.update(task, advance=1, status=status_msg)

    elapsed = time.time() - start_time
    print()
    
    mode_str = "[DRY RUN] " if dry_run else ""
    if update_mode:
        console.print(f"[green]{mode_str}Processed: {processed_count}, Skipped: {skipped_count}[/green]")

    if has_errors:
        print()
        console.print("[red]Warning: Some files were skipped due to missing dimensions[/red]")
        console.print("Please run --validate png to see all entries with missing dimensions")

    action = "Icons would be generated" if dry_run else "Icons generated"
    console.print(f"[green]{mode_str}Done! {action} for {resolution}[/green] [cyan]({format_duration(elapsed)})[/cyan]")
    return 0


def update_csv_hashes(renderer: str, failed: Set[str]) -> None:
    """Record the input hash of every file rendered for all resolutions.

    Files in `failed` keep their old hash so the next --update retries them.
    The hashes are deterministic, so rows that did not change are rewritten
    unchanged.
    """
    rows = []
    try:
        with open(SRC_LIST, "r") as f:
            for row in csv.DictReader(f):
                file_name = row.get("file", "").strip()
                svg_path = SRC_DIR / f"{file_name}.svg"
                if file_name and file_name not in failed and svg_path.exists():
                    row["hash"] = input_hash(
                        svg_path, int(row["width"]), int(row["height"]), renderer
                    )
                rows.append({k: row.get(k, "") for k in CSV_FIELDS})
    except Exception as e:
        console.print(f"[red]Error reading CSV: {e}[/red]")
        return

    try:
        with open(SRC_LIST, "w", newline="") as f:
            writer = csv.DictWriter(f, fieldnames=CSV_FIELDS, lineterminator="\n")
            writer.writeheader()
            writer.writerows(rows)
    except Exception as e:
        console.print(f"[red]Error writing CSV: {e}[/red]")
        return
    print("CSV hashes updated.")


def git_last_change(path: Path) -> Tuple[str, str, str]:
    """Return (date, short hash, subject) of the last commit touching path."""
    try:
        out = subprocess.run(
            ["git", "log", "-1", "--format=%cs%x09%h%x09%s", "--", str(path)],
            cwd=SCRIPT_DIR, check=True, capture_output=True, text=True,
        ).stdout.strip()
    except (subprocess.CalledProcessError, OSError):
        out = ""
    parts = out.split("\t", 2)
    return tuple(parts) if len(parts) == 3 else ("-", "-", "")


def show_status(check: bool, verbose: bool = False) -> int:
    """Report whether every PNG is up to date with its SVG and CSV entry.

    Hashes are computed for the pinned rsvg-convert version without running
    it, so this works without the renderer installed (e.g. in CI). A PNG
    rendered with a different version (--force) counts as stale.
    """
    renderer = f"rsvg-convert {RSVG_CONVERT_VERSION}"
    entries = []
    try:
        with open(SRC_LIST, "r") as f:
            entries = [row for row in csv.DictReader(f) if row.get("file", "").strip()]
    except Exception as e:
        console.print(f"[red]Error reading CSV: {e}[/red]")
        return 1

    listed = {row["file"].strip() for row in entries}
    unlisted = sorted(
        str(p.relative_to(SRC_DIR).with_suffix(""))
        for p in SRC_DIR.glob("**/*.svg")
        if str(p.relative_to(SRC_DIR).with_suffix("")) not in listed
    )

    results = []
    for row in entries:
        file_name = row["file"].strip()
        svg_path = SRC_DIR / f"{file_name}.svg"
        width, height = row.get("width", "").strip(), row.get("height", "").strip()
        missing = [
            res for res in RESOLUTIONS
            if not (BASE_DIR / res / f"{file_name}.png").exists()
        ]
        if not svg_path.exists():
            status = "no svg"
        elif not width.isdigit() or not height.isdigit():
            status = "no size"
        elif missing:
            status = "missing " + ",".join(missing)
        elif not row.get("hash", "").strip():
            status = "no hash"
        elif input_hash(svg_path, int(width), int(height), renderer) != row["hash"].strip():
            status = "stale"
        else:
            status = "up to date"
        results.append((file_name, f"{width}x{height}", svg_path, status))
    for file_name in unlisted:
        results.append((file_name, "", SRC_DIR / f"{file_name}.svg", "not in csv"))

    problems = [r for r in results if r[3] != "up to date"]
    shown = problems if check else results

    rows = []
    for file_name, size, svg_path, status in shown:
        date, commit, subject = git_last_change(svg_path)
        rows.append((date, file_name, size, commit, status, subject))
    rows.sort(key=lambda r: (r[0], r[1]), reverse=True)

    if rows:
        name_w = max(len("file"), *(len(r[1]) for r in rows))
        print(f"{'file':{name_w}}  {'size':>7}  {'svg changed':11}  {'commit':10}  {'status':15}  subject")
        for date, file_name, size, commit, status, subject in rows:
            color = "green" if status == "up to date" else "red"
            console.print(
                f"{file_name:{name_w}}  {size:>7}  {date:11}  {commit:10}  "
                f"[{color}]{status:15}[/{color}]  {subject[:50]}",
                markup=True, soft_wrap=True,
            )
        print()

    if problems:
        console.print(
            f"[red]{len(problems)} of {len(results)} not up to date.[/red] "
            "Run 'convert-gfx.py update-list' if SVGs were added, then "
            f"'convert-gfx.py make all --update' with rsvg-convert {RSVG_CONVERT_VERSION}, "
            "and commit the result."
        )
        return 1 if check else 0
    console.print(f"[green]All {len(results)} up to date.[/green]")
    return 0


def create_parser() -> argparse.ArgumentParser:
    """Create and configure the argument parser."""
    parser = argparse.ArgumentParser(
        description="Convert SVG files to PNG icons for different screen resolutions",
        epilog="Requires: rsvg-convert (default) or resvg command line tool",
        formatter_class=argparse.RawDescriptionHelpFormatter,
    )
    
    # Global options
    parser.add_argument(
        '-v', '--verbose',
        action='store_true',
        help='Show detailed per-file logs while processing'
    )
    
    subparsers = parser.add_subparsers(dest='command', help='Command to execute')
    
    # --validate command
    validate_parser = subparsers.add_parser(
        'validate',
        help='Validate SVG and PNG files',
        description='Validate SVG source files and generated PNG files'
    )
    validate_parser.add_argument(
        'mode',
        choices=['svg', 'png', 'all'],
        help='What to validate: svg (source files), png (generated files), or all (both)'
    )
    validate_parser.add_argument(
        '-v', '--verbose',
        action='store_true',
        help='Show detailed per-file logs while processing'
    )
    
    # --make command
    make_parser = subparsers.add_parser(
        'make',
        help='Generate PNG files from SVG sources',
        description='Convert SVG files to PNG icons for specified resolutions'
    )
    make_parser.add_argument(
        'resolutions',
        nargs='+',
        metavar='RESOLUTION',
        help=f'Resolutions to generate ({", ".join(RESOLUTIONS.keys())}, or "all")'
    )
    make_parser.add_argument(
        '--update',
        action='store_true',
        help='Only regenerate PNGs whose SVG, size or renderer changed since the hash in the CSV (incremental build)'
    )
    make_parser.add_argument(
        '--resvg',
        action='store_true',
        help='Use resvg engine instead of rsvg-convert (default)'
    )
    make_parser.add_argument(
        '--force',
        action='store_true',
        help=f'Convert even if rsvg-convert is not version {RSVG_CONVERT_VERSION}'
    )
    make_parser.add_argument(
        '--dry-run',
        action='store_true',
        help='Show what would be done without actually creating/modifying files'
    )
    make_parser.add_argument(
        '-v', '--verbose',
        action='store_true',
        help='Show detailed per-file logs while processing'
    )
    
    # --update-list command
    update_list_parser = subparsers.add_parser(
        'update-list',
        help='Regenerate convert-gfx-list.csv from existing files',
        description='Regenerate convert-gfx-list.csv with dimensions and modification dates from existing PNGs and SVGs'
    )
    update_list_parser.add_argument(
        '-v', '--verbose',
        action='store_true',
        help='Show detailed per-file logs while processing'
    )
    
    # --status command
    status_parser = subparsers.add_parser(
        'status',
        help='Show whether each PNG is up to date with its SVG',
        description='List each icon with the last commit that changed its SVG and '
                    'whether its PNGs are up to date (newest first)'
    )
    status_parser.add_argument(
        '--check',
        action='store_true',
        help='Only list problems, and exit with an error if any PNG is not up to date'
    )
    status_parser.add_argument(
        '-v', '--verbose',
        action='store_true',
        help='Show detailed per-file logs while processing'
    )

    # --cleanup command
    cleanup_parser = subparsers.add_parser(
        'cleanup',
        help='Remove orphaned PNG files',
        description='Remove PNG files that don\'t have corresponding SVG sources. Optionally remove unreferenced SVG files.'
    )
    cleanup_parser.add_argument(
        '--dry-run',
        action='store_true',
        help='Show what would be deleted without actually deleting files'
    )
    cleanup_parser.add_argument(
        '--include-svg',
        action='store_true',
        help='Also remove SVG files not referenced in CSV (CSV is source of truth)'
    )
    cleanup_parser.add_argument(
        '-v', '--verbose',
        action='store_true',
        help='Show detailed per-file logs while processing'
    )
    
    return parser


def main() -> int:
    """Main entry point."""
    parser = create_parser()
    
    # Handle no arguments - show help
    if len(sys.argv) == 1:
        parser.print_help()
        return 0
    
    args = parser.parse_args()
    
    # Set up logging based on verbose flag
    if args.verbose:
        # Configure rich handler for our logger only
        handler = RichHandler(rich_tracebacks=True)
        logger.setLevel(logging.DEBUG)
        logger.addHandler(handler)
        # Suppress debug output from other libraries (PIL, etc.)
        logging.getLogger('PIL').setLevel(logging.WARNING)
    else:
        # Suppress logging when not verbose
        logger.setLevel(logging.CRITICAL)
    
    # Handle commands
    if args.command == 'validate':
        if args.mode == 'svg':
            return validate_svg(args.verbose)
        elif args.mode == 'png':
            return validate_png(args.verbose)
        elif args.mode == 'all':
            return validate_all(args.verbose)
    
    elif args.command == 'update-list':
        return update_src_list_csv(args.verbose)
    
    elif args.command == 'status':
        return show_status(args.check, args.verbose)

    elif args.command == 'cleanup':
        return cleanup_orphaned_pngs(args.dry_run, args.verbose, args.include_svg)
    
    elif args.command == 'make':
        # Expand "all" to list of resolutions
        resolutions = []
        for res in args.resolutions:
            if res == 'all':
                resolutions.extend(RESOLUTIONS.keys())
            else:
                resolutions.append(res)
        
        # Determine engine
        engine = "resvg" if args.resvg else "rsvg-convert"
        
        # Check for conversion engine
        engine_cmds = {
            "resvg": {
                "Ubuntu/Debian": "sudo apt-get install resvg",
                "macOS": "brew install resvg",
                "Windows": "Download from https://github.com/RazrFalcon/resvg/releases"
            },
            "rsvg-convert": {
                "Ubuntu/Debian": "sudo apt-get install librsvg2-bin",
                "macOS": "brew install librsvg",
                "Windows (MSYS2)": "pacman -S mingw-w64-x86_64-librsvg"
            },
        }
        
        if not check_command(engine, engine_cmds[engine]):
            return 1

        if not check_engine_version(engine, args.force, args.dry_run):
            return 1

        renderer = f"{engine} {get_engine_version(engine) or 'unknown'}"

        # Process each resolution
        failed: Set[str] = set()
        for resolution in resolutions:
            if process_resolution(
                resolution, engine, renderer, args.update, failed, args.verbose, args.dry_run
            ) != 0:
                return 1

        # One hash covers all resolutions, so only record it once every
        # resolution has been rendered from the current inputs
        print()
        if args.dry_run:
            print("CSV hashes not updated (dry run).")
        elif set(resolutions) != set(RESOLUTIONS):
            console.print(
                "[yellow]CSV hashes not updated: not all resolutions were generated. "
                "Run 'make all' to record them.[/yellow]"
            )
        else:
            update_csv_hashes(renderer, failed)
        
        print("All done!")
        return 0
    
    else:
        parser.print_help()
        return 1


if __name__ == "__main__":
    sys.exit(main())
