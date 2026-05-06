"""
HTML报告生成器
"""
import json
from pathlib import Path
from typing import Dict, Any, List
from datetime import datetime
import base64


class ReportGenerator:
    """HTML报告生成器"""

    def __init__(self):
        self.template = self._get_template()

    def generate(self, results_file: Path, output_file: Path):
        """
        生成HTML报告

        Args:
            results_file: JSON结果文件路径
            output_file: 输出HTML文件路径
        """
        with open(results_file, 'r') as f:
            data = json.load(f)

        html = self._render_report(data)

        with open(output_file, 'w', encoding='utf-8') as f:
            f.write(html)

        print(f"HTML report generated: {output_file}")

    def _render_report(self, data: Dict[str, Any]) -> str:
        """渲染HTML报告"""
        system_info_html = self._render_system_info(data['system_info'])
        summary_html = self._render_summary(data['summary'])
        results_html = self._render_results(data['results'])
        charts_html = self._render_charts(data['results'])

        return self.template.format(
            title="HaLa Performance Benchmark Report",
            timestamp=data['timestamp'],
            session_id=data['session_id'],
            system_info=system_info_html,
            summary=summary_html,
            results=results_html,
            charts=charts_html,
        )

    def _render_system_info(self, info: Dict[str, Any]) -> str:
        """渲染系统信息"""
        html = ['<div class="system-info">']
        html.append('<h3>System Information</h3>')

        # Platform
        html.append('<h4>Platform</h4>')
        html.append('<table>')
        for key, value in info['platform'].items():
            html.append(f'<tr><td>{key}</td><td>{value}</td></tr>')
        html.append('</table>')

        # CPU
        html.append('<h4>CPU</h4>')
        html.append('<table>')
        for key, value in info['cpu'].items():
            html.append(f'<tr><td>{key}</td><td>{value}</td></tr>')
        html.append('</table>')

        # Memory
        html.append('<h4>Memory</h4>')
        html.append('<table>')
        for key, value in info['memory'].items():
            if isinstance(value, float):
                html.append(f'<tr><td>{key}</td><td>{value:.2f}</td></tr>')
            else:
                html.append(f'<tr><td>{key}</td><td>{value}</td></tr>')
        html.append('</table>')

        # GPU
        if info['gpu']['available']:
            html.append('<h4>GPU</h4>')
            html.append(f"<p>Backend: {info['gpu'].get('backend', 'Unknown')}</p>")
            for device in info['gpu']['devices']:
                html.append(f"<p>{device}</p>")

        html.append('</div>')
        return '\n'.join(html)

    def _render_summary(self, summary: Dict[str, Any]) -> str:
        """渲染摘要"""
        html = ['<div class="summary">']
        html.append('<h3>Summary</h3>')
        html.append(f"<p>Total tests: {summary['total']}</p>")
        html.append(f"<p>Success: {summary['success']}</p>")
        html.append(f"<p>Failed: {summary['failed']}</p>")
        html.append(f"<p>Success rate: {summary['success_rate']*100:.1f}%</p>")

        html.append('<h4>By Category</h4>')
        html.append('<table>')
        html.append('<tr><th>Category</th><th>Total</th><th>Success</th><th>Failed</th></tr>')
        for cat, stats in summary['categories'].items():
            html.append(f"<tr><td>{cat}</td><td>{stats['total']}</td>"
                       f"<td>{stats['success']}</td><td>{stats['failed']}</td></tr>")
        html.append('</table>')
        html.append('</div>')
        return '\n'.join(html)

    def _render_results(self, results: List[Dict[str, Any]]) -> str:
        """渲染详细结果"""
        html = ['<div class="results">']
        html.append('<h3>Detailed Results</h3>')
        html.append('<table>')
        html.append('<tr><th>Name</th><th>Category</th><th>Status</th>'
                   '<th>Mean (ms)</th><th>Std (ms)</th><th>Min (ms)</th><th>Max (ms)</th></tr>')

        for result in results:
            status_class = 'success' if result['status'] == 'success' else 'failed'
            html.append(f'<tr class="{status_class}">')
            html.append(f"<td>{result['name']}</td>")
            html.append(f"<td>{result['category']}</td>")
            html.append(f"<td>{result['status']}</td>")

            if result['status'] == 'success':
                stats = result['stats']
                html.append(f"<td>{stats['mean']*1000:.2f}</td>")
                html.append(f"<td>{stats['std']*1000:.2f}</td>")
                html.append(f"<td>{stats['min']*1000:.2f}</td>")
                html.append(f"<td>{stats['max']*1000:.2f}</td>")
            else:
                html.append('<td colspan="4">Failed</td>')

            html.append('</tr>')

        html.append('</table>')
        html.append('</div>')
        return '\n'.join(html)

    def _render_charts(self, results: List[Dict[str, Any]]) -> str:
        """渲染图表"""
        # 使用Chart.js生成图表
        successful = [r for r in results if r['status'] == 'success']

        if not successful:
            return '<p>No successful benchmarks to chart</p>'

        # 按类别分组
        by_category = {}
        for result in successful:
            cat = result['category']
            if cat not in by_category:
                by_category[cat] = []
            by_category[cat].append(result)

        html = ['<div class="charts">']
        html.append('<h3>Performance Charts</h3>')

        # 为每个类别生成图表
        for i, (cat, cat_results) in enumerate(by_category.items()):
            html.append(f'<div class="chart-container">')
            html.append(f'<h4>{cat}</h4>')
            html.append(f'<canvas id="chart_{i}"></canvas>')
            html.append('</div>')

            # 生成Chart.js数据
            labels = [r['name'] for r in cat_results]
            means = [r['stats']['mean'] * 1000 for r in cat_results]

            html.append('<script>')
            html.append(f'''
            new Chart(document.getElementById('chart_{i}'), {{
                type: 'bar',
                data: {{
                    labels: {json.dumps(labels)},
                    datasets: [{{
                        label: 'Mean Time (ms)',
                        data: {json.dumps(means)},
                        backgroundColor: 'rgba(54, 162, 235, 0.5)',
                        borderColor: 'rgba(54, 162, 235, 1)',
                        borderWidth: 1
                    }}]
                }},
                options: {{
                    responsive: true,
                    scales: {{
                        y: {{
                            beginAtZero: true,
                            title: {{
                                display: true,
                                text: 'Time (ms)'
                            }}
                        }}
                    }}
                }}
            }});
            ''')
            html.append('</script>')

        html.append('</div>')
        return '\n'.join(html)

    def _get_template(self) -> str:
        """获取HTML模板"""
        return '''<!DOCTYPE html>
<html>
<head>
    <meta charset="UTF-8">
    <title>{title}</title>
    <script src="https://cdn.jsdelivr.net/npm/chart.js"></script>
    <style>
        body {{
            font-family: Arial, sans-serif;
            margin: 20px;
            background-color: #f5f5f5;
        }}
        .container {{
            max-width: 1200px;
            margin: 0 auto;
            background-color: white;
            padding: 20px;
            box-shadow: 0 0 10px rgba(0,0,0,0.1);
        }}
        h1 {{
            color: #333;
            border-bottom: 2px solid #4CAF50;
            padding-bottom: 10px;
        }}
        h3 {{
            color: #555;
            margin-top: 30px;
        }}
        table {{
            width: 100%;
            border-collapse: collapse;
            margin: 20px 0;
        }}
        th, td {{
            padding: 10px;
            text-align: left;
            border-bottom: 1px solid #ddd;
        }}
        th {{
            background-color: #4CAF50;
            color: white;
        }}
        tr.success {{
            background-color: #f0f8f0;
        }}
        tr.failed {{
            background-color: #fff0f0;
        }}
        .chart-container {{
            margin: 30px 0;
            padding: 20px;
            background-color: #fafafa;
            border-radius: 5px;
        }}
        .system-info table {{
            width: auto;
        }}
        .metadata {{
            color: #666;
            font-size: 0.9em;
        }}
    </style>
</head>
<body>
    <div class="container">
        <h1>{title}</h1>
        <p class="metadata">Session ID: {session_id}</p>
        <p class="metadata">Generated: {timestamp}</p>

        {system_info}
        {summary}
        {charts}
        {results}
    </div>
</body>
</html>
'''
