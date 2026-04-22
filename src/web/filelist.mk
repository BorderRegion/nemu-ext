# Copyright (c) 2026 The myCPU contributors
#
# This file is part of an unofficial derivative repository based on NEMU.
# The repository is distributed under Mulan PSL v2; see LICENSE and NOTICE.

# Web interface module

SRCS-$(CONFIG_TARGET_NATIVE_ELF) += src/web/web.c
SRCS-$(CONFIG_TARGET_NATIVE_ELF) += src/web/http_server.c
SRCS-$(CONFIG_TARGET_NATIVE_ELF) += src/web/cpu_state.c
