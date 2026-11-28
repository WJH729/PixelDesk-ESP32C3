"""PlatformIO/SCons pre-build hook: embed the local control page."""
from pathlib import Path
import runpy

Import('env')  # noqa: F821 -- provided by PlatformIO/SCons
project_root = Path(env.subst('$PROJECT_DIR'))  # noqa: F821
runpy.run_path(str(project_root / 'tools/embed_ui.py'), run_name='__main__')
