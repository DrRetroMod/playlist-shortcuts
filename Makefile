# SPDX-License-Identifier: GPL-3.0-only
main_SOURCES := main.c
# library.c calls Apple's library model, whose routines may return with
# `mov pc, lr`: ARM, so their return can't land in Thumb.
main_ARM_SOURCES := library.c
include $(or $(SDK),$(error set SDK to the RepriseOS RVX SDK))/rv.mk

# The RVX loader applies only relocations the linker emitted, and ARM/Thumb
# interworking stubs it generates carry none, so a stub jumps to an
# unrelocated address on the iPod (Lock Screen 0.3.0's OS PANIC). Refuse them.
all: no-stubs
.PHONY: no-stubs
no-stubs: build/playlist-shortcuts.rvx
	@if $(CROSS_COMPILE)nm build/*.elf | grep -E '_from_(arm|thumb)|_veneer'; then \
	    echo "error: linker interworking stubs found (see library.c)" >&2; exit 1; fi
