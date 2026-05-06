import numpy as np

from hala.notebook import hala_notebook_shell_workspace_bridge, to_html


def test_ndarray_html_uses_ascii_truncation_markers():
    array = np.arange(30).reshape(5, 6)

    rendered = to_html(array, max_rows=2, max_cols=3)

    assert '<td style="padding: 3px 8px;">...</td>' in rendered
    assert (
        '<tr><td colspan="100%" style="text-align: center; padding: 3px;">...</td></tr>'
        in rendered
    )
    assert "Shape: 5x6" in rendered
    assert "⋯" not in rendered
    assert "⋮" not in rendered


def test_shell_workspace_bridge_html_exports_typed_notebook_sections():
    bridge = hala_notebook_shell_workspace_bridge("notebook-kernel-teaching-sample")

    rendered = to_html(bridge)

    assert "NotebookShellWorkspaceBridge" in rendered
    assert "Notebook Binding" in rendered
    assert "Notebook Focus" in rendered
    assert "Notebook Recovery State" in rendered
    assert "notebook-teaching-session-recovery" in rendered
