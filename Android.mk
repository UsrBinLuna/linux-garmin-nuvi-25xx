LOCAL_PATH := $(call my-dir)

ifneq ($(strip $(TARGET_NO_KERNEL)),true)

KERNEL_BASE_PATH := $(call my-dir)
KERNEL_ARCH_CONFIGS_BASE_PATH := $(KERNEL_BASE_PATH)/arch/$(TARGET_ARCH)/configs

ifeq ($(KERNEL_TARGET),)
#KERNEL_TARGET := bzImage
#KERNEL_TARGET := uImage
#KERNEL_TARGET := zImage
KERNEL_TARGET := Image
endif

# I understand Android build system discourage to use submake,
# but I don't want to write a complex Android.mk to build kernel.
# This is the simplest way I can think.
mk_kernel := $(MAKE) -C $(KERNEL_BASE_PATH) ARCH=$(TARGET_ARCH) $(if $(SHOW_COMMANDS),V=1)
mk_kernel += CROSS_COMPILE=$(ANDROID_BUILD_TOP)/$(TARGET_TOOLS_PREFIX)
mk_kernel += GARMIN_PART_NUMBER=$(SB_PRODUCT_PART_NUMBER)
ifeq ($(TARGET_BUILD_VARIANT),user)
  mk_kernel += KBUILD_BUILD_TIMESTAMP="$(shell cd $(KERNEL_BASE_PATH); git log -1 --pretty=format:%aD)"
  mk_kernel += KBUILD_BUILD_USER="$(BUILD_USER)"
  mk_kernel += KBUILD_BUILD_HOST="$(BUILD_HOSTNAME)"
  mk_kernel += KBUILD_BUILD_DOMAIN="garmin.com"
  mk_kernel += KCONFIG_NOTIMESTAMP=1
endif

# param PRIVATE_OUTPUT:
# param PRIVATE_MKKERNEL:
# param PRIVATE_CONFIG:
# param PRIVATE_MODULES:
# param PRIVATE_FIRMWARES:
define build-kernel-target
@mkdir -p $(PRIVATE_OUTPUT)
$(hide) + $(PRIVATE_MKKERNEL) $(PRIVATE_CONFIG)
$(hide) + $(PRIVATE_MKKERNEL) $(KERNEL_TARGET)
$(if $(filter build,$(PRIVATE_MODULES)), \
  $(hide) + if [ -n "`grep ^CONFIG_MODULES=y $(PRIVATE_OUTPUT)/.config`" ]; then \
    $(PRIVATE_MKKERNEL) modules; \
    $(PRIVATE_MKKERNEL) INSTALL_MOD_PATH=$(abspath $(TARGET_OUT)) modules_install; \
    rm -f $(TARGET_OUT)/lib/modules/*/{build$(comma)source}; \
  fi \
)
$(if $(filter-out build,$(PRIVATE_MODULES)), \
  $(hide) $(ACP) -r $(PRIVATE_MODULES) $(TARGET_OUT)/lib \
)
$(if $(filter build,$(PRIVATE_FIRMWARES)), \
  $(hide) + if [ -n "`grep ^CONFIG_FIRMWARE_IN_KERNEL=y $(PRIVATE_OUTPUT)/.config`" ]; then \
    $(PRIVATE_MKKERNEL) INSTALL_FW_PATH=$(abspath $(TARGET_OUT))/lib/firmware firmware_install; \
  fi \
)
$(if $(filter-out build,$(PRIVATE_FIRMWARES)), \
  $(hide) $(ACP) -r $(PRIVATE_PREBUILT_FIRMWARES) $(TARGET_OUT)/lib/firmware \
)
endef

# param 1: built target path
# param 2: config name
# param 3: config path
define _define-kernel-target-define-config
$(1): PRIVATE_CONFIG := $(2)
$(1): $(3)
endef

# param 1: output path
# param 2: built target path
# param 3: kernel config or config file path
define _define-kernel-target-select-config
$(eval _defconfig := $(KERNEL_ARCH_CONFIGS_BASE_PATH)/$(strip $(3)))
$(if $(wildcard $(_defconfig)), \
  $(call _define-kernel-target-define-config, \
    $(2),$(3),$(_defconfig)) \
  , \
  $(eval _dotconfig := $(strip $(1))/.config) \
  $(if $(filter $(_dotconfig),$(3)), \
    $(call _define-kernel-target-define-config,$(2),oldconfig,$(3)) \
    , \
    $(call copy-one-file,$(3),$(_dotconfig)) \
    $(call _define-kernel-target-define-config,$(2),oldconfig,$(_dotconfig)) \
  ) \
)
endef

# param 1: kernel target name
# param 2: kernel image name, empty for $(1)
# param 3: kernel config or config file path
# param 4: other prerequisites
# param 5: "build" or prebuilt modules
# param 6: "build" or prebuilt firmwares
define define-kernel-target
_name := $(strip $(1))
_image := $$(if $(strip $(2)),$(strip $(2)),$$(_name))
_output := $(TARGET_OUT_INTERMEDIATES)/$$(_name)
_built := BUILT_KERNEL_$$(_name)_TARGET
$$(_built) := $$(_output)/arch/$(TARGET_ARCH)/boot/$(KERNEL_TARGET)
$$($$(_built)): PRIVATE_OUTPUT := $$(_output)
$$($$(_built)): PRIVATE_MKKERNEL := $(mk_kernel) O=$$(abspath $$(_output))
$$($$(_built)): PRIVATE_MODULES := $(5)
$$($$(_built)): PRIVATE_FIRMWARES := $(6)
$$($$(_built)): $(4) $(filter-out build,$(5) $(6)) | $(ACP)
	$$(build-kernel-target)

$$(eval $$(call _define-kernel-target-select-config,$$(_output),$$($$(_built)),$(3)))

include $(CLEAR_VARS)
LOCAL_MODULE := $$(_name)
LOCAL_MODULE_PATH := $(PRODUCT_OUT)
LOCAL_MODULE_STEM := $$(_image)
LOCAL_MODULE_CLASS := EXECUTABLES

# We cannot use $(BUILD_PREBUILT) for $$($$(_built)) is not yet
# generated at parsing time. It will cause "No rule to make target"
# error.
include $(BUILD_SYSTEM)/base_rules.mk
$$(LOCAL_BUILT_MODULE): $$($$(_built)) | $(ACP)
	$$(transform-prebuilt-to-target)

_installed := INSTALLED_KERNEL_$$(_name)_TARGET
$$(_installed) := $$(LOCAL_INSTALLED_MODULE)
ALL_DEFAULT_INSTALLED_MODULES += $$($$(_installed))

.PHONY: $$(_name)-menuconfig

$$(_name)-menuconfig: PRIVATE_OUTPUT := $$(_output)
$$(_name)-menuconfig:
	$(hide) + $(mk_kernel) O=$$(abspath $$(PRIVATE_OUTPUT)) menuconfig

all-kernel-targets: $$(_name)
endef

.PHONY: all-kernel-targets

ifeq ($(TARGET_PREBUILT_KERNEL),)

ifeq ($(TARGET_KERNEL_CONFIG),)
$(error TARGET_KERNEL_CONFIG not define while no prebuilt kernel available)
endif

$(eval $(call define-kernel-target, \
  kernel, \
  $(notdir $(INSTALLED_KERNEL_TARGET)), \
  $(TARGET_KERNEL_CONFIG), \
  , \
  build $(TARGET_PREBUILT_MODULES), \
  build $(TARGET_PREBUILT_FIRMWARES) \
))

else

$(INSTALLED_KERNEL_TARGET): $(TARGET_PREBUILT_KERNEL) | $(ACP)
	$(copy-file-to-new-target)

endif # TARGET_PREBUILT_KERNEL

ifeq ($(TARGET_PREBUILT_LOADER_KERNEL),)

ifeq ($(TARGET_LOADER_KERNEL_CONFIG),)
TARGET_LOADER_KERNEL_CONFIG := $(TARGET_KERNEL_CONFIG)
ifeq ($(TARGET_LOADER_KERNEL_CONFIG),)
$(error TARGET_LOADER_KERNEL_CONFIG not define while no prebuilt loader kernel available)
endif
endif

loader_kernel_name := loaderkernel
loader_kernel_out := $(TARGET_OUT_INTERMEDIATES)/$(loader_kernel_name)
loader_kernel_ramdisk := $(loader_kernel_out)/ramdisk-recovery.cpio

$(loader_kernel_ramdisk): recoveryimage
	@echo "cpio: $@ <= $(PRODUCT_OUT)/ramdisk-recovery.img"
	$(hide) mkdir -p `dirname $@`
	$(hide) cp -f $(PRODUCT_OUT)/ramdisk-recovery.img $@.gz
	$(hide) gunzip -f $@.gz

loader_kernel_config := $(loader_kernel_out)/.config
loader_kernel_config_orig := $(KERNEL_ARCH_CONFIGS_BASE_PATH)/$(TARGET_LOADER_KERNEL_CONFIG)
$(loader_kernel_config): $(loader_kernel_config_orig) | $(ACP)
	$(copy-file-to-target)
	$(hide) sed -i -e 's!^CONFIG_INITRAMFS_SOURCE=.*!CONFIG_INITRAMFS_SOURCE="$(abspath $(loader_kernel_ramdisk))"\nCONFIG_INITRAMFS_ROOT_UID=0\nCONFIG_INITRAMFS_ROOT_GID=0!' $@

$(eval $(call define-kernel-target, \
  $(loader_kernel_name), \
  $(notdir $(INSTALLED_LOADER_KERNEL_TARGET)), \
  $(loader_kernel_config), \
  $(loader_kernel_ramdisk) \
))

else

$(INSTALLED_LOADER_KERNEL_TARGET): $(TARGET_PREBUILT_LOADER_KERNEL) | $(ACP)
	$(copy-file-to-new-target)

endif # TARGET_PREBUILT_LOADER_KERNEL

endif # TARGET_NO_KERNEL

