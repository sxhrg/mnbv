"""
HaLa configuration management.

The project currently exposes a Python API surface with optional native
acceleration. Older Julia-specific configuration was removed during cleanup so
the repository reads as one coherent codebase instead of multiple competing
product directions.
"""

from dataclasses import dataclass, field
from enum import Enum
import json
import os
from pathlib import Path
from typing import Any, Dict, Optional


class BackendType(Enum):
    """Execution backend preference."""

    PYTHON = "python"
    AUTO = "auto"


class PrecisionType(Enum):
    """Numeric precision policy."""

    SINGLE = "single"
    DOUBLE = "double"
    EXTENDED = "extended"


@dataclass
class DisplayConfig:
    precision: int = 6
    max_rows: int = 20
    max_cols: int = 10
    use_unicode: bool = True
    latex_output: bool = False
    theme: str = "default"


@dataclass
class NumericConfig:
    precision: PrecisionType = PrecisionType.DOUBLE
    tolerance: float = 1e-10
    max_iterations: int = 1000
    use_gpu: bool = False
    parallel: bool = True
    num_threads: Optional[int] = None


@dataclass
class SymbolicConfig:
    auto_simplify: bool = True
    assume_real: bool = False
    evaluation_timeout: float = 30.0


@dataclass
class VisualizationConfig:
    backend: str = "matplotlib"
    figure_size: tuple = (8, 6)
    dpi: int = 100
    style: str = "hala"
    interactive: bool = True
    save_format: str = "png"


@dataclass
class Config:
    """Global HaLa configuration."""

    backend: BackendType = BackendType.AUTO
    display: DisplayConfig = field(default_factory=DisplayConfig)
    numeric: NumericConfig = field(default_factory=NumericConfig)
    symbolic: SymbolicConfig = field(default_factory=SymbolicConfig)
    visualization: VisualizationConfig = field(default_factory=VisualizationConfig)
    cache_dir: Optional[str] = None
    data_dir: Optional[str] = None

    def to_dict(self) -> Dict[str, Any]:
        return {
            "backend": self.backend.value,
            "display": {
                "precision": self.display.precision,
                "max_rows": self.display.max_rows,
                "max_cols": self.display.max_cols,
                "use_unicode": self.display.use_unicode,
                "latex_output": self.display.latex_output,
                "theme": self.display.theme,
            },
            "numeric": {
                "precision": self.numeric.precision.value,
                "tolerance": self.numeric.tolerance,
                "max_iterations": self.numeric.max_iterations,
                "use_gpu": self.numeric.use_gpu,
                "parallel": self.numeric.parallel,
                "num_threads": self.numeric.num_threads,
            },
            "symbolic": {
                "auto_simplify": self.symbolic.auto_simplify,
                "assume_real": self.symbolic.assume_real,
                "evaluation_timeout": self.symbolic.evaluation_timeout,
            },
            "visualization": {
                "backend": self.visualization.backend,
                "figure_size": self.visualization.figure_size,
                "dpi": self.visualization.dpi,
                "style": self.visualization.style,
                "interactive": self.visualization.interactive,
                "save_format": self.visualization.save_format,
            },
            "cache_dir": self.cache_dir,
            "data_dir": self.data_dir,
        }

    @classmethod
    def from_dict(cls, data: Dict[str, Any]) -> "Config":
        config = cls()

        backend_value = data.get("backend", BackendType.AUTO.value)
        # Migrate old Julia-only configs to AUTO instead of failing to load.
        if backend_value == "julia":
            backend_value = BackendType.AUTO.value
        try:
            config.backend = BackendType(backend_value)
        except ValueError:
            config.backend = BackendType.AUTO

        if "display" in data:
            display = data["display"]
            config.display = DisplayConfig(
                precision=display.get("precision", 6),
                max_rows=display.get("max_rows", 20),
                max_cols=display.get("max_cols", 10),
                use_unicode=display.get("use_unicode", True),
                latex_output=display.get("latex_output", False),
                theme=display.get("theme", "default"),
            )

        if "numeric" in data:
            numeric = data["numeric"]
            try:
                precision = PrecisionType(numeric.get("precision", PrecisionType.DOUBLE.value))
            except ValueError:
                precision = PrecisionType.DOUBLE
            config.numeric = NumericConfig(
                precision=precision,
                tolerance=numeric.get("tolerance", 1e-10),
                max_iterations=numeric.get("max_iterations", 1000),
                use_gpu=numeric.get("use_gpu", False),
                parallel=numeric.get("parallel", True),
                num_threads=numeric.get("num_threads"),
            )

        if "symbolic" in data:
            symbolic = data["symbolic"]
            config.symbolic = SymbolicConfig(
                auto_simplify=symbolic.get("auto_simplify", True),
                assume_real=symbolic.get("assume_real", False),
                evaluation_timeout=symbolic.get("evaluation_timeout", 30.0),
            )

        if "visualization" in data:
            visualization = data["visualization"]
            config.visualization = VisualizationConfig(
                backend=visualization.get("backend", "matplotlib"),
                figure_size=tuple(visualization.get("figure_size", (8, 6))),
                dpi=visualization.get("dpi", 100),
                style=visualization.get("style", "hala"),
                interactive=visualization.get("interactive", True),
                save_format=visualization.get("save_format", "png"),
            )

        config.cache_dir = data.get("cache_dir")
        config.data_dir = data.get("data_dir")
        return config

    def save(self, path: Optional[str] = None) -> None:
        target = Path(path or self._get_default_config_path())
        target.parent.mkdir(parents=True, exist_ok=True)
        with target.open("w", encoding="utf-8") as fh:
            json.dump(self.to_dict(), fh, indent=2, ensure_ascii=False)

    @classmethod
    def load(cls, path: Optional[str] = None) -> "Config":
        target = Path(path or cls._get_default_config_path())
        if not target.exists():
            return cls()
        with target.open("r", encoding="utf-8") as fh:
            return cls.from_dict(json.load(fh))

    @staticmethod
    def _get_default_config_path() -> str:
        if os.name == "nt":
            base = os.environ.get("APPDATA", os.path.expanduser("~"))
        else:
            base = os.environ.get("XDG_CONFIG_HOME", os.path.expanduser("~/.config"))
        return os.path.join(base, "hala", "config.json")


_global_config: Optional[Config] = None


def get_config() -> Config:
    global _global_config
    if _global_config is None:
        _global_config = Config.load()
    return _global_config


def set_config(config: Config) -> None:
    global _global_config
    _global_config = config


def reset_config() -> None:
    global _global_config
    _global_config = Config()
