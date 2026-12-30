# pkeX-make configuration syntax

Configuration files are `.INI` files that are necessary for `pkex-make` to generate the module file.

# Sections
## `global`
Common configuration options.
### `name`
Name of the module. Required.
```ini
name = helloworld
```
### `deps`
List of required modules, separated by `,`. Optional.
```ini
deps = pcix,sse2
```

# Example(s)
You can find a few examples to use the tool, after building it, in the `examples` directory. Each `.ini` file contains the command to run.
