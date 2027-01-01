"""Install Brood alongside an existing Settlers II Gold installation."""
import argparse
import ctypes
import hashlib
import json
import os
from pathlib import Path
import platform
import shutil
import subprocess
import sys
import tempfile

BASE = Path(__file__).resolve().parent
DEFAULT = Path.home() / "Games" / "Brood-v40"


def child(folder, name):
    matches = [p for p in folder.iterdir() if p.name.upper() == name]
    if len(matches) > 1:
        raise ValueError(f"Ambiguous names for {name} in {folder}")
    if matches and not matches[0].is_symlink() and matches[0].is_dir():
        return matches[0]


def originals(source, required):
    for subpath in ("", "S2", "SHARE/S25RTTR/S2", "SHARE/S25RTTR"):
        root = source
        for part in Path(subpath).parts:
            root = child(root, part)
            if root is None:
                break
        if root and child(root, "DATA") and child(root, "GFX"):
            break
    else:
        raise ValueError("Select the folder containing Settlers II Gold DATA and GFX.")
    files = {}

    def collect(folder, prefix):
        for p in folder.iterdir():
            key = prefix + "/" + p.name.upper()
            if p.is_symlink() or key in files:
                raise ValueError(f"Link or duplicate filename at {p}. Use a clean copy.")
            if p.is_dir():
                collect(p, key)
            elif p.is_file():
                files[key] = p

    for name in ("DATA", "GFX", "WORLDS"):
        folder = child(root, name)
        if folder:
            collect(folder, name)
    missing = [k for k in required if k not in files or not files[k].stat().st_size]
    if missing:
        raise ValueError("Missing or empty game files including " + ", ".join(missing[:3]))
    return files


def check_runtime(stage):
    exe = stage / "bin/s25client"
    missing = set()
    for path in [exe, *stage.glob("lib/s25rttr/driver/*/*.so")]:
        result = subprocess.run(["ldd", path], capture_output=True, text=True,
                                env=dict(os.environ, LC_ALL="C"), check=True)
        for line in result.stdout.splitlines():
            if "=> not found" in line:
                missing.add(line.split()[0])
    if missing:
        raise ValueError("Install dependencies from README.txt first. Missing " +
                         ", ".join(sorted(missing)))
    subprocess.run([stage / "Play-Brood.sh", "--version"], check=True, timeout=15)


def publish(stage, target):
    # Atomic rename on Linux. RENAME_NOREPLACE protects even empty directories.
    libc = ctypes.CDLL(None, use_errno=True)
    if libc.renameat2(-100, os.fsencode(stage), -100, os.fsencode(target), 1):
        err = ctypes.get_errno()
        raise OSError(err, os.strerror(err), str(target))


def install(source, destination, status):
    if sys.version_info < (3, 11):
        raise ValueError("Python 3.11 or newer is required.")
    if platform.machine() != "x86_64":
        raise ValueError("This package requires x86-64 Linux.")
    if not source.strip() or not destination.strip():
        raise ValueError("Choose both folders.")
    src = Path(source).expanduser().resolve(strict=True)
    dest = Path(destination).expanduser()
    if dest.exists() or dest.is_symlink():
        raise ValueError("Destination already exists. Choose a new folder.")
    dest = dest.resolve()
    if src in dest.parents or BASE in dest.parents:
        raise ValueError("Choose a destination outside the source and installer folders.")
    manifest = json.loads((BASE / "manifest.json").read_text())
    files = originals(src, manifest["requiredGameFiles"])
    dest.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=dest.parent, prefix=".brood-") as tmp:
        stage = Path(tmp) / "game"
        status("Copying and verifying the Linux game files...")
        for key, digest in manifest["files"].items():
            path = BASE / "payload" / key
            if not path.resolve().is_relative_to(BASE / "payload") or ".." in Path(key).parts or Path(key).is_absolute():
                raise ValueError(f"Invalid package path {key}")
            out = stage / key
            out.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(path, out)
            with out.open("rb") as f:
                actual = hashlib.file_digest(f, "sha256").hexdigest()
            if actual != digest:
                raise ValueError(f"Damaged installer file {key}. Extract a fresh download.")
        for key in ("Play-Brood.sh", "bin/s25client"):
            (stage / key).chmod(0o755)
        (stage / "UserData").mkdir()
        check_runtime(stage)
        status("Copying your Settlers II files...")
        for key, path in files.items():
            out = (stage if key.startswith("WORLDS/") else stage / "S2") / key
            out.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(path, out)
        publish(stage, dest)
    return dest / "Play-Brood.sh"


def gui(destination):
    try:
        import tkinter as tk
        from tkinter import filedialog, messagebox, ttk
    except (ImportError, RuntimeError, OSError) as exc:
        sys.exit(f"{exc}. Install python3-tk or use --source. See README.txt.")
    try:
        root = tk.Tk()
    except tk.TclError as exc:
        sys.exit(f"{exc}. Use --source for a terminal installation.")
    root.title("Brood Swarm v40")
    panel = ttk.Frame(root, padding=22)
    panel.pack(fill="both", expand=True)
    panel.columnconfigure(0, weight=1)
    ttk.Label(panel, text="Install Brood Swarm v40", font=("Sans", 16, "bold")).grid(sticky="w")
    ttk.Label(panel, text="Your original game and saves will stay in place.").grid(sticky="w")
    source = tk.StringVar()
    target = tk.StringVar(value=destination)

    def browse(var):
        folder = filedialog.askdirectory(parent=root, mustexist=True)
        if folder:
            var.set(folder if var is source else str(Path(folder) / "Brood-v40"))

    for row, label, var in [(2, "Existing RTTR or Settlers II Gold folder", source),
                            (4, "New installation folder", target)]:
        ttk.Label(panel, text=label).grid(row=row, column=0, sticky="w", pady=(16, 4))
        ttk.Entry(panel, textvariable=var, width=54).grid(row=row+1, column=0, sticky="ew")
        ttk.Button(panel, text="Browse..." if var is source else "Choose parent...",
                   command=lambda v=var: browse(v)).grid(row=row+1, column=1, padx=(10, 0))

    info = ttk.Label(panel)
    info.grid(row=6, column=0, sticky="w", pady=(20, 0))

    def status(msg):
        info.configure(text=msg)
        root.update_idletasks()

    def start():
        button.configure(state="disabled")
        try:
            launcher = install(source.get(), target.get(), status)
        except (OSError, ValueError, subprocess.SubprocessError, KeyError) as exc:
            status("Installation stopped.")
            messagebox.showerror("Could not install", str(exc), parent=root)
            button.configure(state="normal")
            return
        messagebox.showinfo("Ready to play", f"Start the game with\n{launcher}", parent=root)
        root.destroy()

    button = ttk.Button(panel, text="Install", command=start)
    button.grid(row=6, column=1, pady=(20, 0))
    root.mainloop()


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", help="Existing RTTR or S2 folder. Omit for GUI.")
    parser.add_argument("--destination", default=str(DEFAULT), help="New folder to create")
    args = parser.parse_args()
    if args.source is None:
        if not os.getenv("DISPLAY"):
            parser.error("No display. Use --source with your game folder.")
        gui(args.destination)
    else:
        try:
            print("Ready to play\n", install(args.source, args.destination, print))
        except (OSError, ValueError, subprocess.SubprocessError, KeyError) as err:
            sys.exit(f"Installation stopped. {err}")
