# Contributing to OpenAssetTools IW5 Xbox 360

This fork adds the Xbox 360 build of Modern Warfare 3, title update 24 (`IW5Xenon`), to OpenAssetTools.

## Reporting a bug

- Report problems with the IW5 Xbox work in this fork's [Issues](https://github.com/xecli/OpenAssetTools/issues), not on
  Laupetin's OpenAssetTools. Use the **Bug report** template.
- Attach the tool output: run the Linker or Unlinker again with `--log-file <file>` (add `-v` for detailed messages).
- A problem that shows only on the console belongs to the loader; for CodXe IW5 see its
  [troubleshooting page](https://github.com/xecli/codxe/blob/iw5/docs/troubleshooting.md).
- Never attach game files or other copyrighted content.

## Building and testing

- Build as described on the site's [Building from source](https://xecli.github.io/OpenAssetTools/development/building/)
  page.
- Run the unit and system tests, and the checks on the
  [Round-trip checks](https://xecli.github.io/OpenAssetTools/development/round-trip/) page.
- A change must keep the stock-zone round trip byte-identical: every stock zone, unlinked and linked again, gives the
  same bytes as before (apart from the header timestamp).
- Keep a pull request to one change, and say what you tested.

Contributions to Laupetin's OpenAssetTools follow its own rules in [CONTRIBUTING.upstream.md](CONTRIBUTING.upstream.md).
