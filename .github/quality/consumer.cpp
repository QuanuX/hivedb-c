// Copyright (c) 2026 QuanuX
// SPDX-License-Identifier: AGPL-3.0-only
#include <hivedb/hivedb.h>
int main() { return hivedb_abi_version() == HIVEDB_ABI_VERSION ? 0 : 1; }
