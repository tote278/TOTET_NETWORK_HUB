import os
import runpy
from pathlib import Path

Import("env")  # Provided by PlatformIO/SCons.

project = Path(env.subst("$PROJECT_DIR"))
build = Path(env.subst("$BUILD_DIR"))
build.mkdir(parents=True, exist_ok=True)
embed = runpy.run_path(str(project / "scripts" / "embed_web.py"))["encode_assets"]
embed(project / "web", build / "totet_web_assets.c")

# A registry package has version.txt and no .git. Keep ESP-IDF's Git probe
# inside the package even when a shared packages directory is inside a repo.
framework = env.PioPlatform().get_package_dir("framework-espidf")
if framework and not (Path(framework) / ".git").exists():
    ceiling = str(Path(framework).resolve().parent)
    existing = os.environ.get("GIT_CEILING_DIRECTORIES", "")
    git_ceiling = os.pathsep.join(filter(None, (ceiling, existing)))
    os.environ["GIT_CEILING_DIRECTORIES"] = git_ceiling
    env["ENV"]["GIT_CEILING_DIRECTORIES"] = git_ceiling

