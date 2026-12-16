################################################################################
# lnp-host: built from this repository (the checkout that holds the external tree)
################################################################################
LNP_HOST_VERSION = local
LNP_HOST_SITE = $(BR2_EXTERNAL_LIVENPERF_PATH)/../../..
LNP_HOST_SITE_METHOD = local
LNP_HOST_LICENSE = GPL-3.0-only, Apache-2.0 (VIBE FM SDK glue), OFL-1.1 (fonts)
LNP_HOST_LICENSE_FILES = LICENSE LICENSING.md
LNP_HOST_DEPENDENCIES = alsa-lib vibe-fm-sdk host-pkgconf

define LNP_HOST_BUILD_CMDS
	test -f $(@D)/build/gen/felucca_tables.h || { echo "lnp-host: run the generators (build/gen) first"; exit 1; }
	cd $(@D) && $(TARGET_MAKE_ENV) CC="$(TARGET_CC)" ALSA=1 SDL=0 OUT=build/linux-br \
		PKG_CONFIG="$(PKG_CONFIG_HOST_BINARY)" CFLAGS_EXTRA="$(TARGET_CFLAGS)" \
		VIBE_SDK=$(VIBE_FM_SDK_DIR) sh tools/build_linux.sh
endef

define LNP_HOST_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/build/linux-br/lnp-host $(TARGET_DIR)/usr/bin/lnp-host
endef

$(eval $(generic-package))
