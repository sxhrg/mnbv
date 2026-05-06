"""
HaLa Notebook - Interactive Widgets

Provides interactive widgets for Jupyter notebooks including sliders,
interactive plots, progress bars, matrix editors, and animations.
Gracefully degrades when IPython is not available.
"""

import base64
import html as html_module
import io
import numpy as np
from typing import Any, Callable, Dict, List, Optional, Tuple, Union
import warnings
import time

try:
    from IPython.display import display, HTML, clear_output, Javascript
    from IPython.core.getipython import get_ipython
    IPYTHON_AVAILABLE = True
except ImportError:
    IPYTHON_AVAILABLE = False
    display = None
    HTML = None
    clear_output = None


def _coalesce_alias(explicit: Any, alias: Any, *, explicit_name: str, alias_name: str) -> Any:
    """Resolve explicit and alias values, rejecting conflicting inputs."""
    if explicit is None:
        return alias
    if alias is None:
        return explicit
    if explicit != alias:
        raise TypeError(
            f"received both {explicit_name} and {alias_name} with different values"
        )
    return explicit


def _raise_unexpected_kwargs(widget_name: str, kwargs: Dict[str, Any]) -> None:
    """Mirror Python's unexpected-keyword error for unsupported aliases."""
    if not kwargs:
        return
    unexpected = sorted(kwargs)[0]
    raise TypeError(
        f"{widget_name}.__init__() got an unexpected keyword argument '{unexpected}'"
    )


def _normalize_table_data(
    data: Optional[Union[np.ndarray, List[List], List[Any], Tuple[Any, ...]]]
) -> List[List[Any]]:
    """Normalize scalar, 1-D, and 2-D inputs into row-major table data."""
    if data is None:
        return []

    if isinstance(data, np.ndarray):
        array = np.asarray(data)
        if array.ndim == 0:
            return [[array.item()]]
        if array.ndim == 1:
            return [array.tolist()]
        if array.ndim == 2:
            return array.tolist()
        raise ValueError("TableWidget only supports scalar, 1-D, or 2-D array data")

    if isinstance(data, (str, bytes, bytearray)):
        return [[data]]

    try:
        rows = list(data)
    except TypeError:
        return [[data]]
    if not rows:
        return []

    first = rows[0]
    if isinstance(first, (list, tuple, np.ndarray)):
        normalized_rows: List[List[Any]] = []
        for row in rows:
            if isinstance(row, np.ndarray):
                row_array = np.asarray(row)
                if row_array.ndim == 0:
                    normalized_rows.append([row_array.item()])
                elif row_array.ndim == 1:
                    normalized_rows.append(row_array.tolist())
                else:
                    raise ValueError("TableWidget rows must be scalar or 1-D sequences")
            else:
                normalized_rows.append(list(row))
        return normalized_rows

    return [rows]


# ===================================================================
# Slider Widget
# ===================================================================

class Slider:
    """Interactive parameter slider for Jupyter notebooks."""

    _default_min = 0.0
    _default_max = 1.0
    _default_step = 0.01

    def __init__(self, min_val: Optional[float] = None, max_val: Optional[float] = None,
                 step: Optional[float] = None, default: Optional[float] = None,
                 label: str = "", callback: Optional[Callable] = None, **kwargs: Any):
        min_val = _coalesce_alias(
            min_val, kwargs.pop("min", None),
            explicit_name="min_val", alias_name="min",
        )
        max_val = _coalesce_alias(
            max_val, kwargs.pop("max", None),
            explicit_name="max_val", alias_name="max",
        )
        default = _coalesce_alias(
            default, kwargs.pop("value", None),
            explicit_name="default", alias_name="value",
        )
        description = kwargs.pop("description", None)
        _raise_unexpected_kwargs(type(self).__name__, kwargs)

        if description is not None:
            if label and label != description:
                raise TypeError("received both label and description with different values")
            label = description

        self.min_val = self._coerce_bound(
            self._default_min if min_val is None else min_val
        )
        self.max_val = self._coerce_bound(
            self._default_max if max_val is None else max_val
        )
        self.step = self._coerce_step(
            self._default_step if step is None else step
        )
        if self.max_val < self.min_val:
            raise ValueError("max_val must be greater than or equal to min_val")
        if self.step <= 0:
            raise ValueError("step must be positive")

        initial_value = self.min_val if default is None else default
        self._value = self._clamp_value(initial_value)
        self.label = str(label)
        self.callback = callback
        self._widget = None

    def _coerce_bound(self, value: Any) -> float:
        return float(value)

    def _coerce_step(self, value: Any) -> float:
        return float(value)

    def _clamp_value(self, value: Any) -> float:
        numeric = float(value)
        return min(max(numeric, self.min_val), self.max_val)

    def _build_ipywidget(self, widgets: Any, *, description: str,
                         continuous_update: bool):
        return widgets.FloatSlider(
            value=float(self._value),
            min=float(self.min_val),
            max=float(self.max_val),
            step=float(self.step),
            description=description,
            continuous_update=continuous_update,
            readout_format='.4g',
        )

    @property
    def value(self) -> float:
        if self._widget is not None:
            try:
                return float(self._widget.value)
            except Exception:
                pass
        return self._value

    @value.setter
    def value(self, v: float):
        self._value = self._clamp_value(v)
        if self._widget is not None:
            try:
                self._widget.value = self._value
            except Exception:
                pass

    def display(self):
        """Render the slider in the notebook."""
        if not IPYTHON_AVAILABLE:
            print(f"[Slider] {self.label}: {self._value} "
                  f"(range: {self.min_val} - {self.max_val})")
            return

        try:
            import ipywidgets as widgets
            self._widget = self._build_ipywidget(
                widgets,
                description=self.label or "Value:",
                continuous_update=False,
            )
            if self.callback:
                self._widget.observe(
                    lambda change: self.callback(change['new']),
                    names='value'
                )
            display(self._widget)
        except ImportError:
            # Fallback: HTML range input
            html = f"""
            <div style="margin: 5px 0;">
                <label>{self.label}: <b>{self._value:.4g}</b></label>
                <br/>
                <input type="range" min="{self.min_val}" max="{self.max_val}"
                       step="{self.step}" value="{self._value}"
                       style="width: 300px;">
                <span>{self.min_val:.4g} — {self.max_val:.4g}</span>
            </div>
            """
            display(HTML(html))


class IntSlider(Slider):
    """Integer slider variant."""

    _default_min = 0
    _default_max = 100
    _default_step = 1

    def __init__(self, min_val: Optional[int] = None, max_val: Optional[int] = None,
                 step: Optional[int] = None, default: Optional[int] = None,
                 label: str = "", callback: Optional[Callable] = None, **kwargs: Any):
        super().__init__(
            min_val=min_val,
            max_val=max_val,
            step=step,
            default=default,
            label=label,
            callback=callback,
            **kwargs,
        )

    def _coerce_bound(self, value: Any) -> int:
        return int(value)

    def _coerce_step(self, value: Any) -> int:
        return int(value)

    def _clamp_value(self, value: Any) -> int:
        numeric = int(value)
        return min(max(numeric, self.min_val), self.max_val)

    def _build_ipywidget(self, widgets: Any, *, description: str,
                         continuous_update: bool):
        return widgets.IntSlider(
            value=int(self._value),
            min=int(self.min_val),
            max=int(self.max_val),
            step=int(self.step),
            description=description,
            continuous_update=continuous_update,
        )

    @property
    def value(self) -> int:
        return int(super().value)


# ===================================================================
# PlotWidget - Interactive plot with parameter controls
# ===================================================================

class PlotWidget:
    """Interactive plot with slider controls for parameters."""

    def __init__(self, plot_func: Callable, params: Optional[Dict[str, Slider]] = None,
                 figsize: Tuple[float, float] = (8, 5)):
        """
        Parameters
        ----------
        plot_func : callable
            Function that takes (fig, ax, **param_values) and draws the plot.
        params : dict of str -> Slider
            Named parameter sliders.
        figsize : tuple
        """
        self.plot_func = plot_func
        self.params = params or {}
        self.figsize = figsize
        self._fig = None
        self._ax = None

    def _update(self, **kwargs):
        """Redraw the plot with current parameter values."""
        import matplotlib.pyplot as plt

        if self._fig is None:
            self._fig, self._ax = plt.subplots(figsize=self.figsize)

        self._ax.clear()
        param_values = {name: slider.value for name, slider in self.params.items()}
        param_values.update(kwargs)
        self.plot_func(self._fig, self._ax, **param_values)
        self._fig.canvas.draw_idle()

    def display(self):
        """Render the interactive plot."""
        if not IPYTHON_AVAILABLE:
            print("[PlotWidget] Cannot display interactive plot outside Jupyter")
            return

        try:
            import ipywidgets as widgets
            import matplotlib.pyplot as plt

            self._fig, self._ax = plt.subplots(figsize=self.figsize)

            slider_widgets = {}
            for name, slider in self.params.items():
                w = slider._build_ipywidget(
                    widgets,
                    description=slider.label or name,
                    continuous_update=False,
                )
                slider_widgets[name] = w

            def on_change(change):
                self._ax.clear()
                vals = {n: w.value for n, w in slider_widgets.items()}
                self.plot_func(self._fig, self._ax, **vals)
                self._fig.canvas.draw_idle()

            for w in slider_widgets.values():
                w.observe(on_change, names='value')

            controls = widgets.VBox(list(slider_widgets.values()))
            display(controls)

            # Initial draw
            vals = {n: w.value for n, w in slider_widgets.items()}
            self.plot_func(self._fig, self._ax, **vals)
            plt.show()

        except ImportError:
            import matplotlib.pyplot as plt
            self._fig, self._ax = plt.subplots(figsize=self.figsize)
            vals = {name: slider._value for name, slider in self.params.items()}
            self.plot_func(self._fig, self._ax, **vals)
            plt.show()

    def save(self, filepath: str, dpi: int = 150):
        """Save current plot to file."""
        if self._fig is not None:
            self._fig.savefig(filepath, dpi=dpi, bbox_inches='tight')


# ===================================================================
# MatrixWidget - Editable matrix display
# ===================================================================

class MatrixWidget:
    """Display and optionally edit a matrix in the notebook."""

    def __init__(self, matrix: np.ndarray, editable: bool = False,
                 label: str = "", fmt: str = ".4g"):
        self.matrix = np.asarray(matrix, dtype=float)
        self.editable = editable
        self.label = label
        self.fmt = fmt
        self._on_change = None

    def on_change(self, callback: Callable):
        """Register callback for matrix changes."""
        self._on_change = callback

    def display(self):
        """Render the matrix as an HTML table."""
        if not IPYTHON_AVAILABLE:
            print(f"[Matrix] {self.label}")
            print(self.matrix)
            return

        rows, cols = self.matrix.shape
        html = '<div style="font-family: monospace; margin: 10px 0;">'
        if self.label:
            html += f'<b>{self.label}</b><br/>'

        html += '<table style="border-collapse: collapse;">'
        # Header row with column indices
        html += '<tr><td></td>'
        for j in range(cols):
            html += f'<td style="padding: 2px 6px; text-align: center; color: #888; font-size: 0.8em;">{j}</td>'
        html += '</tr>'

        for i in range(rows):
            html += f'<tr><td style="padding: 2px 6px; color: #888; font-size: 0.8em;">{i}</td>'
            for j in range(cols):
                val = self.matrix[i, j]
                cell = f"{val:{self.fmt}}"
                style = "padding: 4px 8px; text-align: right; border: 1px solid #ddd;"
                if self.editable:
                    html += f'<td style="{style}" contenteditable="true">{cell}</td>'
                else:
                    html += f'<td style="{style}">{cell}</td>'
            html += '</tr>'

        html += '</table>'
        html += f'<span style="color: #888; font-size: 0.8em;">Shape: {rows}×{cols}</span>'
        html += '</div>'
        display(HTML(html))

    def to_latex(self) -> str:
        """Convert matrix to LaTeX string."""
        rows, cols = self.matrix.shape
        lines = []
        lines.append(r'\begin{bmatrix}')
        for i in range(rows):
            row_str = ' & '.join(f"{self.matrix[i, j]:{self.fmt}}" for j in range(cols))
            lines.append(row_str + (r' \\' if i < rows - 1 else ''))
        lines.append(r'\end{bmatrix}')
        return '\n'.join(lines)


# ===================================================================
# TableWidget - Data table display
# ===================================================================

class TableWidget:
    """Display tabular data in the notebook."""

    def __init__(self, data: Optional[Union[np.ndarray, List[List], List[Any], Tuple[Any, ...]]] = None,
                 headers: Optional[List[str]] = None,
                 sortable: bool = True, max_rows: int = 50):
        self.data = _normalize_table_data(data)
        self.headers = list(headers) if headers is not None else None
        self.sortable = sortable
        self.max_rows = max_rows
        self._sort_col = None
        self._sort_asc = True

    def sort_by(self, column: int, ascending: bool = True):
        """Sort data by column index."""
        self.data.sort(key=lambda row: row[column] if column < len(row) else 0,
                       reverse=not ascending)
        self._sort_col = column
        self._sort_asc = ascending

    def filter_rows(self, predicate: Callable) -> 'TableWidget':
        """Return new TableWidget with filtered rows."""
        filtered = [row for row in self.data if predicate(row)]
        return TableWidget(
            filtered,
            headers=self.headers,
            sortable=self.sortable,
            max_rows=self.max_rows,
        )

    def display(self):
        """Render the table."""
        if not IPYTHON_AVAILABLE:
            if self.headers:
                print('\t'.join(str(h) for h in self.headers))
                print('-' * 40)
            if not self.data:
                print("[Empty table]")
                return
            for row in self.data[:self.max_rows]:
                print('\t'.join(str(v) for v in row))
            if len(self.data) > self.max_rows:
                print(f'... ({len(self.data) - self.max_rows} more rows)')
            return

        html = '<table style="border-collapse: collapse; font-family: monospace;">'

        if self.headers:
            html += '<tr>'
            for i, h in enumerate(self.headers):
                arrow = ''
                if self._sort_col == i:
                    arrow = ' ▲' if self._sort_asc else ' ▼'
                html += (f'<th style="padding: 6px 10px; border: 1px solid #ccc; '
                         f'background: #f5f5f5; text-align: left;">{h}{arrow}</th>')
            html += '</tr>'

        if self.data:
            for row in self.data[:self.max_rows]:
                html += '<tr>'
                for val in row:
                    if isinstance(val, float):
                        cell = f"{val:.6g}"
                    else:
                        cell = str(val)
                    html += f'<td style="padding: 4px 10px; border: 1px solid #ddd;">{cell}</td>'
                html += '</tr>'
        else:
            colspan = max(len(self.headers or []), 1)
            html += (
                f'<tr><td colspan="{colspan}" '
                'style="padding: 10px; border: 1px solid #ddd; color: #888; '
                'font-style: italic;">Empty table</td></tr>'
            )

        html += '</table>'

        if len(self.data) > self.max_rows:
            html += f'<p style="color: #888;">Showing {self.max_rows} of {len(self.data)} rows</p>'

        display(HTML(html))


# ===================================================================
# ProgressWidget - Progress bar
# ===================================================================

class ProgressWidget:
    """Progress bar for long-running computations."""

    def __init__(self, total: int, description: str = "Progress"):
        self.total = total
        self.description = description
        self._current = 0
        self._start_time = time.time()
        self._widget = None

    def update(self, n: int = 1):
        """Increment progress by n."""
        self._current = min(self._current + n, self.total)
        self._render()

    def set(self, value: int):
        """Set progress to specific value."""
        self._current = min(value, self.total)
        self._render()

    def _render(self):
        elapsed = time.time() - self._start_time
        pct = self._current / max(self.total, 1) * 100

        if self._current > 0:
            eta = elapsed / self._current * (self.total - self._current)
            eta_str = f"ETA: {eta:.1f}s"
        else:
            eta_str = "ETA: --"

        if not IPYTHON_AVAILABLE:
            bar_len = 30
            filled = int(bar_len * self._current / max(self.total, 1))
            bar = '█' * filled + '░' * (bar_len - filled)
            print(f"\r{self.description}: |{bar}| {pct:.1f}% "
                  f"[{self._current}/{self.total}] {eta_str}", end='', flush=True)
            if self._current >= self.total:
                print()
            return

        try:
            if self._widget is None:
                import ipywidgets as widgets
                self._widget = widgets.IntProgress(
                    value=self._current,
                    min=0,
                    max=self.total,
                    description=self.description,
                    bar_style='info',
                )
                display(self._widget)
            self._widget.value = self._current
            if self._current >= self.total:
                self._widget.bar_style = 'success'
        except ImportError:
            bar_len = 40
            filled = int(bar_len * self._current / max(self.total, 1))
            bar_html = (f'<div style="background: #e0e0e0; width: 300px; '
                        f'border-radius: 4px; overflow: hidden;">'
                        f'<div style="background: #4CAF50; width: {pct:.1f}%; '
                        f'height: 20px; border-radius: 4px;"></div></div>')
            clear_output(wait=True)
            display(HTML(
                f'<div>{self.description}: {pct:.1f}% '
                f'[{self._current}/{self.total}] {eta_str}{bar_html}</div>'
            ))

    def display(self):
        """Show the progress bar."""
        self._render()

    def __enter__(self):
        self._start_time = time.time()
        return self

    def __exit__(self, *args):
        self._current = self.total
        self._render()


# ===================================================================
# CodeWidget - Syntax highlighted code display
# ===================================================================

class CodeWidget:
    """Display syntax-highlighted code in the notebook."""

    def __init__(self, code: str, language: str = 'python',
                 title: Optional[str] = None):
        self.code = code
        self.language = language
        self.title = title

    def display(self):
        if not IPYTHON_AVAILABLE:
            if self.title:
                print(f"--- {self.title} ---")
            print(self.code)
            return

        html = '<div style="margin: 10px 0;">'
        if self.title:
            html += f'<b style="color: #333;">{self.title}</b>'

        # Use <pre><code> with basic styling
        escaped = (self.code.replace('&', '&amp;')
                   .replace('<', '&lt;').replace('>', '&gt;'))
        html += (f'<pre style="background: #f8f8f8; padding: 12px; '
                 f'border-radius: 4px; border: 1px solid #ddd; '
                 f'overflow-x: auto; font-size: 13px;">'
                 f'<code class="language-{self.language}">{escaped}</code></pre>')
        html += '</div>'
        display(HTML(html))


# ===================================================================
# AnimationWidget - Frame-by-frame animation
# ===================================================================

class AnimationWidget:
    """Create frame-by-frame animations in the notebook."""

    def __init__(self, frames_func: Callable, n_frames: int,
                 interval_ms: int = 100, figsize: Tuple[float, float] = (6, 4)):
        """
        Parameters
        ----------
        frames_func : callable
            Function(fig, ax, frame_index) that draws each frame.
        n_frames : int
        interval_ms : int
            Delay between frames in milliseconds.
        figsize : tuple
        """
        self.frames_func = frames_func
        self.n_frames = n_frames
        self.interval_ms = interval_ms
        self.figsize = figsize
        self._playing = False

    def display(self):
        """Render the animation."""
        if not IPYTHON_AVAILABLE:
            print(f"[Animation] {self.n_frames} frames, "
                  f"{self.interval_ms}ms interval")
            return

        try:
            import matplotlib.pyplot as plt
            from matplotlib.animation import FuncAnimation
            from IPython.display import HTML as IPyHTML

            fig, ax = plt.subplots(figsize=self.figsize)

            def animate(i):
                ax.clear()
                self.frames_func(fig, ax, i)

            anim = FuncAnimation(fig, animate, frames=self.n_frames,
                                 interval=self.interval_ms, blit=False)

            # Try to display as HTML5 video
            try:
                html = anim.to_jshtml()
                plt.close(fig)
                display(IPyHTML(html))
            except Exception:
                plt.show()

        except ImportError:
            print(f"[Animation] matplotlib required for animation display")

    def save(self, filepath: str, fps: Optional[int] = None):
        """Save animation to file (gif or mp4)."""
        import matplotlib.pyplot as plt
        from matplotlib.animation import FuncAnimation

        if fps is None:
            fps = max(1, 1000 // self.interval_ms)

        fig, ax = plt.subplots(figsize=self.figsize)

        def animate(i):
            ax.clear()
            self.frames_func(fig, ax, i)

        anim = FuncAnimation(fig, animate, frames=self.n_frames,
                             interval=self.interval_ms)

        if filepath.endswith('.gif'):
            anim.save(filepath, writer='pillow', fps=fps)
        else:
            anim.save(filepath, fps=fps)
        plt.close(fig)


# ===================================================================
# Structured panel helpers
# ===================================================================

def _plot_panel_to_html(plot_func: Callable, *, title: str = "",
                        figsize: Tuple[float, float] = (6, 4)) -> str:
    """Render a matplotlib panel to an inline PNG-backed HTML fragment."""
    try:
        import matplotlib.pyplot as plt
    except ImportError:
        label = title or "Plot"
        return (
            '<div style="padding: 12px; color: #8a3b12; background: #fff4ec; '
            'border: 1px solid #f2c4ac; border-radius: 6px;">'
            f'matplotlib is required to render "{html_module.escape(label)}"</div>'
        )

    fig, ax = plt.subplots(figsize=figsize)
    try:
        plot_func(fig, ax)
        if title:
            ax.set_title(title)
        buffer = io.BytesIO()
        fig.tight_layout()
        fig.savefig(buffer, format="png", dpi=150, bbox_inches="tight")
        encoded = base64.b64encode(buffer.getvalue()).decode("ascii")
        return (
            '<div style="text-align: center;">'
            f'<img alt="{html_module.escape(title or "plot panel")}" '
            f'src="data:image/png;base64,{encoded}" '
            'style="max-width: 100%; height: auto; display: block; margin: 0 auto;"/>'
            '</div>'
        )
    finally:
        plt.close(fig)


def _panel_content_to_html(content: Any, *, kind: str,
                           title: str = "",
                           figsize: Tuple[float, float] = (6, 4)) -> str:
    """Render supported dashboard/comparison content into HTML."""
    if kind == "plot":
        return _plot_panel_to_html(content, title=title, figsize=figsize)

    if kind == "html":
        return str(content)

    if isinstance(content, str):
        return (
            '<pre style="margin: 0; white-space: pre-wrap; word-break: break-word; '
            'background: #f8f8f8; padding: 12px; border-radius: 6px; '
            'border: 1px solid #ddd;">'
            f'{html_module.escape(content)}</pre>'
        )

    from hala.notebook.export import to_html

    return to_html(content)


def _panel_content_to_markdown(content: Any, *, kind: str, title: str = "") -> str:
    """Render supported dashboard/comparison content into a text fallback."""
    heading = title or "Panel"
    if kind == "plot":
        return f"### {heading}\n\n[Plot panel available in notebook display mode]"

    if kind == "html":
        return f"### {heading}\n\n[Raw HTML panel available in notebook display mode]"

    if isinstance(content, str):
        return f"### {heading}\n\n```\n{content}\n```"

    from hala.notebook.export import to_markdown

    return f"### {heading}\n\n{to_markdown(content)}"


def _wrap_panel_html(title: str, body_html: str) -> str:
    header = ""
    if title:
        header = (
            '<div style="padding: 10px 14px; border-bottom: 1px solid #e4e7eb; '
            'font-weight: 600; color: #243447; background: #f7f9fc;">'
            f'{html_module.escape(title)}</div>'
        )
    return (
        '<section style="border: 1px solid #d8dde6; border-radius: 10px; '
        'background: #ffffff; overflow: hidden; min-width: 0;">'
        f"{header}"
        '<div style="padding: 12px; min-width: 0;">'
        f"{body_html}"
        '</div>'
        '</section>'
    )


# ===================================================================
# ComparisonWidget - Side-by-side comparison
# ===================================================================

class ComparisonWidget:
    """Display two plots or notebook objects side by side for comparison."""

    def __init__(self, plot_func_left: Any, plot_func_right: Any,
                 title_left: str = "Left", title_right: str = "Right",
                 figsize: Tuple[float, float] = (12, 5)):
        self.plot_func_left = plot_func_left
        self.plot_func_right = plot_func_right
        self.title_left = title_left
        self.title_right = title_right
        self.figsize = figsize

    def _panel_kind(self, content: Any) -> str:
        return "plot" if callable(content) else "object"

    def to_html(self) -> str:
        """Render the comparison as an HTML two-column layout."""
        panel_figsize = (
            max(float(self.figsize[0]) / 2.0, 2.0),
            max(float(self.figsize[1]), 2.0),
        )
        left_html = _panel_content_to_html(
            self.plot_func_left,
            kind=self._panel_kind(self.plot_func_left),
            title=self.title_left,
            figsize=panel_figsize,
        )
        right_html = _panel_content_to_html(
            self.plot_func_right,
            kind=self._panel_kind(self.plot_func_right),
            title=self.title_right,
            figsize=panel_figsize,
        )
        return (
            '<div style="display: grid; grid-template-columns: repeat(2, minmax(0, 1fr)); '
            'gap: 14px; align-items: start;">'
            f'{_wrap_panel_html(self.title_left, left_html)}'
            f'{_wrap_panel_html(self.title_right, right_html)}'
            '</div>'
        )

    def to_markdown(self) -> str:
        """Render the comparison using the plain-text/markdown fallback."""
        return "\n\n".join(
            (
                _panel_content_to_markdown(
                    self.plot_func_left,
                    kind=self._panel_kind(self.plot_func_left),
                    title=self.title_left,
                ),
                _panel_content_to_markdown(
                    self.plot_func_right,
                    kind=self._panel_kind(self.plot_func_right),
                    title=self.title_right,
                ),
            )
        )

    def display(self):
        if not IPYTHON_AVAILABLE:
            print(self.to_markdown())
            return
        display(HTML(self.to_html()))


# ===================================================================
# DashboardWidget - Multi-panel dashboard
# ===================================================================

class DashboardWidget:
    """Create a multi-panel dashboard for plots, notebook objects, or HTML."""

    def __init__(self, n_rows: int = 1, n_cols: int = 2,
                 figsize: Optional[Tuple[float, float]] = None):
        self.n_rows = n_rows
        self.n_cols = n_cols
        self.figsize = figsize or (5 * n_cols, 4 * n_rows)
        self._panels: Dict[Tuple[int, int], Dict[str, Any]] = {}

    def add_panel(self, row: int, col: int, plot_func: Callable,
                  title: str = ""):
        """Add a plot-rendering callable to a specific panel position."""
        self._panels[(row, col)] = {
            "kind": "plot",
            "content": plot_func,
            "title": title,
        }

    def add_object_panel(self, row: int, col: int, obj: Any,
                         title: str = ""):
        """Add a structured notebook object or plain value to a panel."""
        self._panels[(row, col)] = {
            "kind": "object",
            "content": obj,
            "title": title,
        }

    def add_html_panel(self, row: int, col: int, html: str,
                       title: str = ""):
        """Add a raw HTML panel for notebook-only display."""
        self._panels[(row, col)] = {
            "kind": "html",
            "content": html,
            "title": title,
        }

    def clear_panel(self, row: int, col: int):
        """Remove any existing panel content at the given position."""
        self._panels.pop((row, col), None)

    def to_html(self) -> str:
        """Render the dashboard as an HTML grid."""
        panel_figsize = (
            max(float(self.figsize[0]) / max(self.n_cols, 1), 2.0),
            max(float(self.figsize[1]) / max(self.n_rows, 1), 2.0),
        )
        parts = [
            '<div style="display: grid; '
            f'grid-template-columns: repeat({self.n_cols}, minmax(0, 1fr)); '
            'gap: 14px; align-items: start;">'
        ]
        for row in range(self.n_rows):
            for col in range(self.n_cols):
                spec = self._panels.get((row, col))
                if spec is None:
                    parts.append(
                        _wrap_panel_html(
                            "",
                            '<div style="color: #8c959f; min-height: 96px; display: flex; '
                            'align-items: center; justify-content: center; '
                            'background: #fafbfc; border: 1px dashed #d0d7de; '
                            'border-radius: 6px;">Empty panel</div>',
                        )
                    )
                    continue
                body_html = _panel_content_to_html(
                    spec["content"],
                    kind=str(spec["kind"]),
                    title=str(spec.get("title", "")),
                    figsize=panel_figsize,
                )
                parts.append(_wrap_panel_html(str(spec.get("title", "")), body_html))
        parts.append("</div>")
        return "".join(parts)

    def to_markdown(self) -> str:
        """Render the dashboard in a plain-text/markdown fallback form."""
        sections: List[str] = []
        for row in range(self.n_rows):
            for col in range(self.n_cols):
                spec = self._panels.get((row, col))
                title = f"Panel {row},{col}"
                if spec is None:
                    sections.append(f"### {title}\n\n[Empty panel]")
                    continue
                effective_title = str(spec.get("title", "")) or title
                sections.append(
                    _panel_content_to_markdown(
                        spec["content"],
                        kind=str(spec["kind"]),
                        title=effective_title,
                    )
                )
        return "\n\n".join(sections)

    def display(self):
        if not IPYTHON_AVAILABLE:
            print(self.to_markdown())
            return
        display(HTML(self.to_html()))
