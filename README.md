<div align="center">
  <a href="https://quanux.org/HiveDB"><img src="assets/hivedb-hero-terminal.svg" width="100%" alt="QuanuX HiveDB · C interface · Read and reconcile a capture through ABI v1."></a>
  <img src="assets/hivedb-pillars-matrix.svg" width="100%" alt="Pin · ID and root · Obtain from the producer → Lookup · 85 ns · cutoff 3 · No eligible observation → Advance · 85 ns · cutoff 4 · Read the late print">
  <img src="assets/hivedb-formal-specs.svg" width="100%" alt="HiveDBC · HiveDB::c · CMake 3.31+   /   POSIX">
</div>

<div align="center">

# QuanuX HiveDB · C interface

**How can an older application replay the same decision?**

[Worked example](#worked-example) · [Install](#rolling-install) · [Build from source](#build-from-source) · [HiveDB core](https://github.com/QuanuX/HiveDB) · [Downloads](https://quanux.org/HiveDB#install)

</div>

A C11 or C++17 consumer can keep a snapshot handle open and issue repeated lookups through fixed-width types. The C++26 storage engine stays behind the ABI. Explicit status codes distinguish an empty result from a failed read.

## Worked example

For a handle opened over a feed with exchange times `100, 90, 100, 80, 130`, the first call returns `HIVEDB_NOT_FOUND`. The second returns `HIVEDB_OK` and `row.arrival_seq` is 4. Read fields only after success.

```c
hivedb_row_v1 row = {0};
hivedb_status_v1 before = hivedb_v1_as_of(snapshot, 85, 3, &row);
hivedb_status_v1 after = hivedb_v1_as_of(snapshot, 85, 4, &row);
```

[C header and status codes](plugins/include/hivedb/hivedb.h) · `HIVEDB_ABI_VERSION` 1

Open against a trusted `hivedb_pin_v1`, then release the handle with `hivedb_v1_close` after use. On a full writer build, retain the request, parent and input until publication is certain. Use `hivedb_v1_resolve` for an uncertain append. A reader-only build cannot create or append.

## Rolling install

This selection builds **HiveDBC 0.2.0** in the HiveDB rolling distribution. The RC4 bundle pairs the 0.2.0 extensions with the 0.1.0 native SDK. On Linux or macOS, provide CMake 3.31+, a C++26 toolchain and the [prerequisites below](#build-from-source).

```sh
conda create -n hivedb --override-channels -c QuanuX/label/rolling hivedb
conda activate hivedb
hive-plugins install --plugin c
```

The installer includes HiveDB dependencies. Supply external development libraries separately. Use the paths printed by the installer if your prefix or release changes. To select this frozen beta in a fresh environment, use `-c QuanuX/label/beta hivedb=0.2.0rc4` in place of the rolling channel and package above.

## Build from source

This component requires HiveDB 0.1.0 EXACT CONFIG. Use `prerequisites` for the installed prefixes separated by semicolons and `prefix` for a new installation directory.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX="$prefix" -DCMAKE_PREFIX_PATH="$prerequisites"
cmake --build build --parallel
cmake --install build
```

Import the installed target in a project with an existing `review` executable.

```cmake
find_package(HiveDBC 0.2.0 EXACT CONFIG REQUIRED)
target_link_libraries(review PRIVATE HiveDB::c)
```

Keep this prefix separate from earlier combined HiveDBPlugins installations. Use a consistent core mode and compatible toolchain across linked packages.

## Ownership and license

**Copyright © 2026 QuanuX.** QuanuX develops and maintains HiveDB and does not accept outside contributions.

QuanuX licenses this component under the [GNU Affero General Public License, version 3 only](LICENSE) (`AGPL-3.0-only`). See [NOTICE](NOTICE) for attribution.
