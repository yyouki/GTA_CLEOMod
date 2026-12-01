# CLEO Android 2.0.1 source provenance

Reference repository: https://github.com/cleolibrary/CLEO-ANDROID  
Pinned source revision: `4c20d9a0a89688a8526fc2a802631ac178449d9d`  
Upstream license: BSD 3-Clause; see [LICENSE](LICENSE).

This directory contains the upstream license and provenance note only. The upstream implementation has not been copied into this repository. The portable control-flow module in `runtime/cleo_vm/` is a new, separately tested implementation of the limited control-flow behavior observed in upstream `src/core.cpp` (`process_opcodes`, source lines 1077–1214).

The upstream project remains the authoritative source for legacy behavior and its license terms. Any future source files copied or adapted from it must retain the required notices and be reviewed individually before integration.
