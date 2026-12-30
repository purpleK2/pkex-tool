# pkeX-tool
Tool that creates [pkeX](https://github.com/purpleK2/pkex)-compliant kernel modules.
The program requires an ELF file and a configuration file.
The config format is explained [here](CONFIG.md).

# Building
Make sure to have [Meson](https://mesonbuild.com/) and a C compiler installed.
```sh
meson setup build
meson compile -C build
```

# Usage
```bash
./pkex-make <path/to/elf> <path/to/config> <path/to/output.pkex>
```
