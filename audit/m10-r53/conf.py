"""Optional Sphinx rendering of the repository-required Markdown audit report."""
from pygments.lexers.special import TextLexer

project = "VeloSim M10 r53 Independent Audit"
extensions = ["myst_parser"]
source_suffix = {".md": "markdown"}
master_doc = "REPORT"
exclude_patterns = ["CODEX.md", "PLAN.md", "README.md", "review-disposition.md",
                    "tool/**", "tests/**", "probes/**", "evidence/**"]
html_theme = "alabaster"


def setup(app):
    # GitHub renders the Mermaid diagram; the optional offline Sphinx edition
    # retains its source without needing a browser or a JavaScript dependency.
    app.add_lexer("mermaid", TextLexer)
