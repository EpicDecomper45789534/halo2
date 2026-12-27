#!/usr/bin/env python3
"""Summarize the objdiff reports of all versions: print them, or with --readme write them into README.md.

`ninja progress` and `ninja readme` run this. After `ninja -k 0 VERSION`, use
`--built VERSION` for a local comparison that counts unbuilt objects as unmatched.
"""

import argparse
import collections
import json
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

START = "<!-- progress: written by `ninja readme`, do not edit -->"
END = "<!-- /progress -->"
BAR = 20
ROOT = Path(__file__).resolve().parent.parent


class Total:
    def __init__(self):
        self.code = self.matched_code = self.functions = self.matched_functions = self.files = self.matched_files = 0

    def add(self, measures):
        get = lambda key: int(measures.get(key, 0))
        self.code += get("total_code")
        self.matched_code += get("matched_code")
        self.functions += get("total_functions")
        self.matched_functions += get("matched_functions")
        self.files += 1
        # A file with nothing but tables counts by its data.
        what = "functions" if get("total_functions") else "data"
        self.matched_files += get(f"total_{what}") > 0 and get(f"matched_{what}") == get(f"total_{what}")

    @property
    def percent(self):
        return 100 * self.matched_code / self.code if self.code else 0.0


def percent_text(total, digits=2):
    """Rounded down, so that 100% means all of it, and never 0 when something matches."""
    if not total.code:
        return "no code"
    scale = 10 ** digits
    value = 100 * scale * total.matched_code // total.code / scale
    return f"<{1 / scale:.{digits}f}%" if total.matched_code and not value else f"{value:.{digits}f}%"


def bar(total):
    filled = BAR * total.matched_code // total.code if total.code else 0
    return "█" * filled + "░" * (BAR - filled)


def collect(report):
    overall, folders = Total(), collections.defaultdict(Total)
    for unit in report["units"]:
        overall.add(unit["measures"])
        folders[unit["metadata"]["source_path"].split("source/", 1)[1].split("/")[0]].add(unit["measures"])
    return overall, dict(sorted(folders.items()))


def built_project(folder, version, plan, project):
    """Keep every target, comparing only objects that Ninja would leave alone."""
    units = project["units"]
    sources = {u["metadata"]["source_path"] for u in units}
    stale = set()
    prefix = f"CL {version} "
    for line in plan.splitlines():
        line = line.replace("\\", "/")
        if line == "ninja: no work to do.":
            continue
        # The standalone VC2005 PCH rule has no version in its description.
        # Ninja lists its dependent object jobs separately.
        if line.startswith("CL  versions/") and line.endswith(".h"):
            continue
        source = line.removeprefix(prefix)
        if not line.startswith(prefix) or source not in sources:
            raise SystemExit(f"Unexpected Ninja output: {line}")
        stale.add(source)

    # The temporary project sits one directory below the original one.
    project["build_base"] = project["build_target"] = False
    for unit in units:
        unit["target_path"] = "../" + unit["target_path"]
        if "base_path" in unit:
            if unit["metadata"]["source_path"] in stale or not (folder / unit["base_path"]).is_file():
                del unit["base_path"]
            else:
                unit["base_path"] = "../" + unit["base_path"]
    return project


def compare_built(version, verify=False):
    os.chdir(ROOT)
    sys.path.insert(0, str(ROOT))
    import bootstrap

    bootstrap.select(version)
    folder = bootstrap.BUILD_DIR
    config = config_of(folder / "report.json")
    if verify:
        import verify_matches
        if version != verify_matches.TU_VERSION:
            raise SystemExit(f"--verify is only supported for {verify_matches.TU_VERSION}")
    if not (folder / "objdiff.json").is_file():
        raise SystemExit(f"Run bootstrap.py with the originals for {version} first")
    generation = bootstrap.split_generation()
    plan = subprocess.check_output(["ninja", "-n", version], text=True, env={**os.environ, "NINJA_STATUS": ""})
    project = built_project(folder, version, plan, bootstrap.comparison_project())
    units = project["units"]
    built = sum("base_path" in u for u in units)
    with tempfile.TemporaryDirectory(dir=folder) as work:
        path = Path(work) / "report.json"
        (path.parent / "objdiff.json").write_text(json.dumps(project), encoding="utf-8")
        subprocess.run([bootstrap.tool("objdiff-cli"), "report", "generate", "-p", work, "-o", path], check=True)
        report = json.loads(path.read_text(encoding="utf-8"))
        if sorted(u["name"] for u in units) != sorted(u["name"] for u in report["units"]):
            raise SystemExit("Object inventory changed during comparison")
        if verify:
            verify_matches.verify(project, report, work)
    if generation != bootstrap.split_generation():
        raise SystemExit(f"{version}: the split changed during comparison. Rerun after bootstrap.py finishes.")
    print(f"Local comparison: {built} / {len(units)} objects up to date. Missing or stale objects count as unmatched.")
    return config, *collect(report)


def config_of(report):
    """The config.json of a report's version: its folder in build/ has the name of the one in config/."""
    text = (ROOT / "config" / report.parent.name / "config.json").read_text(encoding="utf-8")
    return json.loads(re.sub(r"^\s*//.*$", "", text, flags=re.MULTILINE))


def markdown(results):
    """Two tables: a line with a bar for each version in progress, and a line for each build whose versions are complete."""
    open_, complete = [], collections.defaultdict(list)
    for config, t, _ in results:
        number, day, program = config["title"].split(" (")[0].split(", ", 2)
        if t.matched_code == t.code and t.matched_functions == t.functions and t.matched_files == t.files:
            system = "Windows" if program.endswith(".exe") else "Xbox"
            complete[number, day, system].append((config["name"], t.functions, config.get("reconstructed_map", False)))
        else:
            open_.append(f"| **{config['name']}** | `{program}`, {day} | `{bar(t)}` **{percent_text(t, 1)}** "
                         f"| {t.matched_functions:,} / {t.functions:,} |")
    lines = []
    if open_:
        lines += ["### In progress", "", "| Version | Program | Code matched | Functions |", "|---|---|---|--:|", *open_, ""]
    if complete:
        lines += ["### Complete", "", "| Build | | Versions | Functions |", "|---|---|---|--:|"]
        for (number, day, system), found in sorted(complete.items()):
            names = " ".join(f"`{name}`" for name, _, _ in sorted(found))
            count = sum(functions for _, functions, _ in found)
            note = " identified" if any(reconstructed for _, _, reconstructed in found) else ""
            lines.append(f"| **{day}** [`{number}`](versions/{number}/source) | {system} | {names} | {count:,}{note} |")
    return "\n".join(lines).rstrip(), sum(map(len, complete.values()))


def update_readme(path, text, badge):
    readme = path.read_text(encoding="utf-8")
    if readme.count(START) != 1 or readme.count(END) != 1:
        raise SystemExit(f"{path}: expected one `{START}` and one `{END}`")
    before, rest = readme.split(START)
    after = rest.split(END)[1]
    updated = f"{before}{START}\n{text}\n{END}{after}"
    updated = re.sub(r"(badge/Programs_matched-)[^-]*-", lambda m: f"{m[1]}{badge}-", updated)
    if updated != readme:
        path.write_text(updated, encoding="utf-8", newline="\n")
        print(f"Updated {path}")
    else:
        print(f"{path} is up to date")


def mcc_progress(readme):
    """The partial map has no denominator for the whole game. Keep it outside the complete-build table."""
    import mcc
    from contextlib import chdir

    with chdir(ROOT):
        matched, total, size = mcc.compare()
    if readme:
        start, end = "<!-- mcc: tools/progress.py --mcc -->", "<!-- /mcc -->"
        text = readme.read_text(encoding="utf-8")
        if start not in text and text.count(END) == 1:
            text = text.replace(END, f"{END}\n\n{start}\n{end}")
        if text.count(start) != 1 or text.count(end) != 1:
            raise SystemExit(f"{readme}: missing or duplicate MCC markers")
        before, rest = text.split(start)
        after = rest.split(end)[1]
        line = (f"[MCC, July 2023](docs/mcc_2023.md) has **{matched:,} of {total:,} mapped functions** "
                f"matching byte for byte ({size:,} bytes). The map is partial. Assertions in 7,615 functions "
                "name files also present in the Vista source tree. The full original Halo 2 function count is unknown. "
                "The Anniversary engine and libraries are excluded.")
        readme.write_text(f"{before}{start}\n{line}\n{end}{after}", encoding="utf-8", newline="\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("reports", type=Path, nargs="*")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--readme", type=Path, help="write the summary into this file instead of printing it")
    mode.add_argument("--built", metavar="VERSION", help="compare the up-to-date objects of this version")
    parser.add_argument("--verify", action="store_true", help="check --built tu15_debug matches against the original XBE bytes")
    parser.add_argument("--mcc", action="store_true", help="build and report just the partial July 2023 MCC map")
    args = parser.parse_args()
    if args.mcc:
        if args.reports or args.built or args.verify:
            parser.error("--mcc accepts only --readme")
        return mcc_progress(args.readme)
    if bool(args.built) == bool(args.reports):
        parser.error("specify report paths or --built VERSION")
    if args.verify and not args.built:
        parser.error("--verify requires --built VERSION")
    if args.built:
        results = [compare_built(args.built, args.verify)]
    else:
        results = [(config_of(path), *collect(json.loads(path.read_text(encoding="utf-8")))) for path in args.reports]
    if args.readme:
        text, complete = markdown(results)
        update_readme(args.readme, text, f"{complete}%20of%20{len(results)}")
        return
    for config, overall, folders in results:
        print(config["title"])
        for name, t in [*folders.items(), ("total", overall)]:
            print(f"{name:<14} {t.matched_functions:>6} / {t.functions:<6} functions   {percent_text(t, 3):>8} of code   "
                  f"{t.matched_files:>3} / {t.files} files")


if __name__ == "__main__":
    main()
