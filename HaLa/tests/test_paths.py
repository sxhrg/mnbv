from pathlib import Path

from hala._paths import hala_package_root, hala_project_root, hala_resolve_path, hala_resource_root


def _write_file(path: Path, content: str = "") -> Path:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(content, encoding="utf-8")
    return path


def _make_installed_layout(root: Path) -> Path:
    package_root = root / "Lib" / "site-packages" / "hala"
    _write_file(package_root / "__init__.py", "__all__ = []\n")
    return _write_file(package_root / "_module.py", "# test module\n")


def _make_source_layout(root: Path) -> Path:
    package_root = root / "src" / "hala"
    _write_file(package_root / "__init__.py", "__all__ = []\n")
    return _write_file(package_root / "_module.py", "# test module\n")


def test_hala_path_helpers_use_repo_root_for_src_layout(tmp_path):
    module_file = _make_source_layout(tmp_path)
    asset = _write_file(tmp_path / "rsrc" / "hala-circuit" / "assets" / "probe.json", "{}\n")

    assert hala_package_root(module_file) == tmp_path / "src" / "hala"
    assert hala_project_root(module_file) == tmp_path
    assert hala_resolve_path(module_file, "rsrc/hala-circuit/assets/probe.json") == asset
    assert hala_resource_root(module_file, "hala-circuit") == tmp_path / "rsrc" / "hala-circuit"


def test_hala_resolve_path_prefers_site_packages_rsrc_when_present(tmp_path):
    module_file = _make_installed_layout(tmp_path)
    asset = _write_file(
        tmp_path / "Lib" / "site-packages" / "rsrc" / "hala-circuit" / "assets" / "probe.json",
        "{}\n",
    )

    resolved = hala_resolve_path(module_file, "rsrc/hala-circuit/assets/probe.json")

    assert hala_package_root(module_file) == tmp_path / "Lib" / "site-packages" / "hala"
    assert hala_project_root(module_file) == tmp_path / "Lib" / "site-packages"
    assert resolved == asset


def test_hala_resolve_path_falls_back_to_legacy_lib_rsrc(tmp_path):
    module_file = _make_installed_layout(tmp_path)
    asset = _write_file(tmp_path / "Lib" / "rsrc" / "hala-ode" / "foundation_packet.json", "{}\n")

    resolved = hala_resolve_path(module_file, "rsrc/hala-ode/foundation_packet.json")

    assert resolved == asset


def test_hala_resolve_path_falls_back_to_package_local_rsrc(tmp_path):
    module_file = _make_installed_layout(tmp_path)
    package_root = tmp_path / "Lib" / "site-packages" / "hala"
    asset = _write_file(package_root / "rsrc" / "hala-graph" / "assets" / "probe.json", "{}\n")

    resolved = hala_resolve_path(module_file, "rsrc/hala-graph/assets/probe.json")

    assert resolved == asset
