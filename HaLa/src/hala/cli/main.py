"""
CLI entrypoint for the HaLa package.
"""

import argparse
import json
import sys
from pathlib import Path
from typing import List, Optional


def create_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        prog="hala",
        description="HaLa - scientific computing platform",
        epilog="More information: https://github.com/hala-project/hala",
    )
    parser.add_argument("--version", "-v", action="store_true", help="show version information")
    parser.add_argument(
        "--backend",
        "-b",
        choices=["python", "auto"],
        default="auto",
        help="execution backend preference (default: auto)",
    )
    parser.add_argument("script", nargs="?", help="script file to execute")
    parser.add_argument("--interactive", "-i", action="store_true", help="enter REPL after running a script")
    parser.add_argument("--no-banner", action="store_true", help="suppress startup banner")
    parser.add_argument("--config", "-c", help="path to config file")
    parser.add_argument(
        "--convergence-status",
        action="store_true",
        help="print whole-machine convergence status and exit",
    )
    parser.add_argument(
        "--convergence-json",
        action="store_true",
        help="print whole-machine convergence status as JSON and exit",
    )
    return parser


def create_workspace_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        prog="hala workspace",
        description="Inspect and rebuild HaLa project engineering space indexes",
    )
    subcommands = parser.add_subparsers(dest="workspace_command", required=True)

    rebuild = subcommands.add_parser("rebuild", help="rebuild the project engineering space index")
    rebuild.add_argument("--root", default=".", help="workspace root for generated indexes")
    rebuild.add_argument("--json", action="store_true", help="print the summary as JSON")

    list_cmd = subcommands.add_parser("list", help="list project packages or workspace entries")
    list_cmd.add_argument("--root", default=".", help="workspace root for generated indexes")
    list_cmd.add_argument(
        "--kind",
        choices=["packages", "entries"],
        default="entries",
        help="record kind to list",
    )
    list_cmd.add_argument("--foundation", help="filter by foundation id")
    list_cmd.add_argument("--text", help="substring filter against indexed record JSON")
    list_cmd.add_argument("--route-target", help="workspace entry integration target filter")
    list_cmd.add_argument("--limit", type=int, default=20, help="maximum records to print")
    list_cmd.add_argument("--json", action="store_true", help="print records as JSON")

    routes = subcommands.add_parser("routes", help="print the project route index")
    routes.add_argument("--root", default=".", help="workspace root for generated indexes")
    routes.add_argument("--foundation", help="filter by foundation id")
    routes.add_argument("--json", action="store_true", help="print routes as JSON")

    export = subcommands.add_parser("export", help="export the project engineering space snapshot")
    export.add_argument("--root", default=".", help="workspace root for generated indexes")
    export.add_argument("--destination", help="destination JSON path")
    export.add_argument("--json", action="store_true", help="print export metadata as JSON")

    registry = subcommands.add_parser("registry", help="print discovered direction workspace entries")
    registry.add_argument("--target", help="filter by canonical target")
    registry.add_argument("--crate", help="filter by Rust crate directory")
    registry.add_argument("--limit", type=int, default=64, help="maximum records to print")
    registry.add_argument("--json", action="store_true", help="print records as JSON")
    registry.add_argument(
        "--summary",
        action="store_true",
        help="print registry summary instead of individual records",
    )

    return parser


def print_version() -> None:
    from hala import __version__

    print(f"HaLa {__version__}")
    print("Scientific computing platform")


def print_banner() -> None:
    from hala import __version__

    banner = f"""
  _    _       _
 | |  | |     | |
 | |__| | __ _| |     __ _
 |  __  |/ _` | |    / _` |
 | |  | | (_| | |___| (_| |
 |_|  |_|\\__,_|______\\__,_|

 HaLa v{__version__} - type help() for help, exit() to quit
"""
    print(banner)


def print_convergence_status(*, as_json: bool = False) -> None:
    from hala.core import (
        master_application_convergence_status,
        master_application_convergence_status_text,
    )

    if as_json:
        print(json.dumps(master_application_convergence_status(), ensure_ascii=False, indent=2))
        return
    print(master_application_convergence_status_text())


def _print_json(payload) -> None:
    print(json.dumps(payload, ensure_ascii=False, indent=2))


def _registry(root: str):
    from hala.core import ProjectEngineeringSpaceRegistry

    return ProjectEngineeringSpaceRegistry(Path(root))


def _workspace_record_identity(record) -> str:
    if hasattr(record, "workspace_entry_id"):
        return record.workspace_entry_id
    return record.package_id


def _print_workspace_records(records, *, as_json: bool) -> None:
    if as_json:
        _print_json([record.to_dict() for record in records])
        return
    for record in records:
        targets = ",".join(record.integration_targets)
        print(
            f"{record.foundation_id}\t{_workspace_record_identity(record)}\t"
            f"{targets}\t{record.asset_path}"
        )


def run_workspace_command(args: List[str]) -> int:
    parser = create_workspace_parser()
    parsed = parser.parse_args(args)

    if parsed.workspace_command == "registry":
        from hala.core import workspace_entry_registry_manifest

        manifest = workspace_entry_registry_manifest()
        if parsed.summary:
            summary = {
                "packet": manifest["packet"],
                "record_count": manifest["record_count"],
                "crate_count": manifest["crate_count"],
                "target_coverage": manifest["target_coverage"],
                "schema_styles": manifest["schema_styles"],
            }
            if parsed.json:
                _print_json(summary)
            else:
                print(f"Packet: {summary['packet']}")
                print(f"Records: {summary['record_count']}")
                print(f"Crates: {summary['crate_count']}")
                for target, count in summary["target_coverage"].items():
                    print(f"TargetCoverage: {target}={count}")
            return 0

        records = manifest["records"]
        if parsed.target:
            records = [
                record
                for record in records
                if parsed.target in record["canonical_targets"]
            ]
        if parsed.crate:
            records = [record for record in records if record["crate"] == parsed.crate]
        records = records[: parsed.limit]
        if parsed.json:
            _print_json(records)
        else:
            for record in records:
                targets = ",".join(record["canonical_targets"])
                print(f"{record['crate']}\t{record['entry_id']}\t{targets}\t{record['asset_path']}")
        return 0

    registry = _registry(parsed.root)

    if parsed.workspace_command == "rebuild":
        summary = registry.rebuild_from_snapshot()
        if parsed.json:
            _print_json(summary.to_dict())
        else:
            print(f"IndexPath: {summary.index_path}")
            print(f"ProjectPackages: {summary.registered_package_count}")
            print(f"WorkspaceEntries: {summary.registered_workspace_entry_count}")
            print(f"Routes: {summary.registered_route_count}")
            print(f"Foundations: {summary.registered_foundation_count}")
        return 0

    if parsed.workspace_command == "list":
        if parsed.kind == "packages":
            records = registry.list_project_packages(
                foundation_id=parsed.foundation,
                text=parsed.text,
                limit=parsed.limit,
            )
        else:
            records = registry.list_workspace_entries(
                foundation_id=parsed.foundation,
                route_target=parsed.route_target,
                text=parsed.text,
                limit=parsed.limit,
            )
        _print_workspace_records(records, as_json=parsed.json)
        return 0

    if parsed.workspace_command == "routes":
        route_index = registry.route_index()
        if parsed.foundation:
            route_index = {
                parsed.foundation: route_index.get(parsed.foundation, ()),
            }
        if parsed.json:
            _print_json({key: list(value) for key, value in route_index.items()})
        else:
            for foundation_id, routes in route_index.items():
                for route in routes:
                    print(f"{foundation_id}\t{route}")
        return 0

    if parsed.workspace_command == "export":
        export_path = registry.export_snapshot(parsed.destination)
        if parsed.json:
            _print_json({"export_path": str(export_path)})
        else:
            print(f"ExportPath: {export_path}")
        return 0

    parser.error(f"unsupported workspace command: {parsed.workspace_command}")
    return 2


def run_script(filepath: str) -> int:
    try:
        with open(filepath, "r", encoding="utf-8") as fh:
            code = fh.read()

        from hala.cli.repl import create_namespace

        namespace = create_namespace()
        compiled = compile(code, filepath, "exec")
        exec(compiled, namespace)
        return 0
    except FileNotFoundError:
        print(f"error: file not found: {filepath}", file=sys.stderr)
        return 1
    except SyntaxError as exc:
        print(f"syntax error: {exc}", file=sys.stderr)
        return 1
    except Exception as exc:  # pragma: no cover - runtime path
        print(f"execution error: {exc}", file=sys.stderr)
        return 1


def main(args: Optional[List[str]] = None) -> int:
    if args is None:
        args = sys.argv[1:]
    if args and args[0] == "workspace":
        return run_workspace_command(args[1:])

    parser = create_parser()
    parsed_args = parser.parse_args(args)

    if parsed_args.version:
        print_version()
        return 0

    if parsed_args.convergence_status or parsed_args.convergence_json:
        print_convergence_status(as_json=parsed_args.convergence_json)
        return 0

    if parsed_args.config:
        from hala.core.config import Config, set_config

        set_config(Config.load(parsed_args.config))

    if parsed_args.backend != "auto":
        from hala.core.config import BackendType, get_config

        config = get_config()
        config.backend = BackendType(parsed_args.backend)

    if parsed_args.script:
        result = run_script(parsed_args.script)
        if not parsed_args.interactive:
            return result

    if not parsed_args.no_banner:
        print_banner()

    from hala.cli.repl import REPL

    repl = REPL()
    repl.run()
    return 0


if __name__ == "__main__":
    sys.exit(main())
