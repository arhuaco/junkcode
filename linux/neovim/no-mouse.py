import os
from pathlib import Path

xdg_config = os.environ.get("XDG_CONFIG_HOME")
base_dir = Path(xdg_config).expanduser() if xdg_config else Path.home() / ".config"

app_name = os.environ.get("NVIM_APPNAME") or "nvim"
config_dir = base_dir / app_name

config_dir.mkdir(parents=True, exist_ok=True)

init_lua = config_dir / "init.lua"
init_vim = config_dir / "init.vim"

if init_vim.exists() and not init_lua.exists():
    config_file = init_vim
    setting = "set mouse="
else:
    config_file = init_lua
    setting = 'vim.opt.mouse = ""'

existing_content = (
    config_file.read_text(encoding="utf-8") if config_file.exists() else ""
)

lines = existing_content.rstrip().splitlines()

if lines and lines[-1].strip() == setting:
    print(f"Mouse already disabled in {config_file}")
else:
    prefix = "\n" if existing_content and not existing_content.endswith("\n") else ""

    with config_file.open("a", encoding="utf-8") as f:
        f.write(f"{prefix}{setting}\n")

    print(f"Mouse disabled in {config_file}")
