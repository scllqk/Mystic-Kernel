# SPDX-License-Identifier: GPL-2.0-only
include ../../scripts/Makefile.include

ifeq ($(srctree),)
srctree := $(patsubst %/,%,$(dir $(CURDIR)))
srctree := $(patsubst %/,%,$(dir $(srctree)))
srctree := $(patsubst %/,%,$(dir $(srctree)))
endif

ifeq ($(V),1)
  Q =
  msg =
else
  Q = @
  msg = @printf '  %-8s %s%s\n' "$(1)" "$(notdir $(2))" "$(if $(3), $(3))";
  MAKEFLAGS=--no-print-directory
endif

HOSTAR ?= ar
HOSTCC ?= gcc
HOSTLD ?= ld
AR       = $(HOSTAR)
CC       = $(HOSTCC)
LD       = $(HOSTLD)

OUTPUT ?= $(srctree)/tools/bpf/resolve_btfids/

SUBCMD_SRC := $(srctree)/tools/lib/subcmd/
SUBCMDOBJ  := $(OUTPUT)/libsubcmd.a

BINARY     := $(OUTPUT)/resolve_btfids
OBJS       := $(OUTPUT)/main.o $(OUTPUT)/btf_compat.o \
              $(OUTPUT)/rbtree.o $(OUTPUT)/string.o $(OUTPUT)/str_error_r.o
LIB_OBJS   := $(filter-out $(OUTPUT)/main.o $(OUTPUT)/btf_compat.o,$(OBJS))

all: $(BINARY)

$(OUTPUT):
	$(call msg,MKDIR,,$@)
	$(Q)mkdir -p $(OUTPUT)

$(LIB_OBJS): | $(OUTPUT)
	$(call msg,CC,,$@)
	$(Q)$(CC) $(CFLAGS) -c -o $@ $(srctree)/tools/lib/$(notdir $(@:.o=.c))

$(filter-out $(LIB_OBJS),$(OBJS)): | $(OUTPUT)
	$(call msg,CC,,$@)
	$(Q)$(CC) $(CFLAGS) -c -o $@ $(srctree)/tools/bpf/resolve_btfids/$(notdir $(@:.o=.c))

$(SUBCMDOBJ): fixdep FORCE
	$(Q)$(MAKE) -C $(SUBCMD_SRC) OUTPUT=$(OUTPUT)

CFLAGS := -g -D__EXPORTED_HEADERS__ \
          -I$(srctree)/tools/include \
          -I$(srctree)/tools/include/uapi \
          -I$(srctree)/tools/lib \
          -I$(SUBCMD_SRC)

LIBS = -lelf -lz

export srctree OUTPUT CFLAGS Q
include $(srctree)/tools/build/Makefile.include

$(BINARY): $(SUBCMDOBJ) $(OBJS)
	$(call msg,LINK,$@)
	$(Q)$(CC) $(OBJS) $(LDFLAGS) -o $@ $(SUBCMDOBJ) $(LIBS)

libsubcmd-clean:
	$(Q)$(MAKE) -C $(SUBCMD_SRC) OUTPUT=$(OUTPUT) clean

clean: libsubcmd-clean fixdep-clean
	$(call msg,CLEAN,$(BINARY))
	$(Q)$(RM) -f $(BINARY); \
	$(RM) -rf $(if $(OUTPUT),$(OUTPUT),.)/feature; \
	find $(if $(OUTPUT),$(OUTPUT),.) -name \*.o -or -name \*.o.cmd -or -name \*.o.d | xargs $(RM)

FORCE:

.PHONY: all FORCE clean
