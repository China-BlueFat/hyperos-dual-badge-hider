#!/usr/bin/env python3
"""Assemble the final APK from aapt2 base, DEX, native lib and LSPosed descriptors."""
import os
import sys
import zipfile

def main():
    if len(sys.argv) != 6:
        print("usage: assemble.py <base.apk> <classes.dex> <libbadgenative.so> <xposed_dir> <out.apk>")
        sys.exit(2)
    base, dex, native, xposed_dir, out = sys.argv[1:]
    names = ["java_init.list", "native_init.list", "module.prop", "scope.list"]
    with zipfile.ZipFile(base) as zin, zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED) as zout:
        for item in zin.infolist():
            zi = zipfile.ZipInfo(item.filename, date_time=item.date_time)
            # targetSdk >= 30 requires resources.arsc to be stored uncompressed.
            # Native libs must also be stored (and later 16KB-aligned by zipalign).
            zi.compress_type = (
                zipfile.ZIP_STORED
                if item.filename == "resources.arsc" or item.filename.startswith("lib/")
                else zipfile.ZIP_DEFLATED
            )
            zi.external_attr = item.external_attr
            zout.writestr(zi, zin.read(item.filename))
        for name in names:
            with open(os.path.join(xposed_dir, name), "rb") as f:
                zout.writestr("META-INF/xposed/" + name, f.read())
        with open(dex, "rb") as f:
            zout.writestr("classes.dex", f.read())
        zi = zipfile.ZipInfo("lib/arm64-v8a/libbadgenative.so", date_time=(2026, 12, 7, 15, 27, 0))
        zi.compress_type = zipfile.ZIP_STORED
        with open(native, "rb") as f:
            zout.writestr(zi, f.read())
    print("wrote", out)

if __name__ == "__main__":
    main()
