################################################################################
# lnp-host: built from this repository (the checkout that holds the external tree)
################################################################################
LNP_HOST_VERSION = local
LNP_HOST_SITE = $(BR2_EXTERNAL_LIVENPERF_PATH)/../../..
LNP_HOST_SITE_METHOD = local
LNP_HOST_LICENSE = GPL-3.0-only, Apache-2.0 (VIBE FM SDK glue), OFL-1.1 (fonts)
LNP_HOST_LICENSE_FILES = LICENSE LICENSING.md targets/vibe/third-party/VIBE-FM-SDK-LICENSE-Apache-2.0.txt \
	targets/vibe/third-party/VIBE-FM-SDK-NOTICE.txt targets/vibe/third-party/VIBE-FM-SDK-LICENSE-FONTS-OFL-1.1.txt
LNP_HOST_DEPENDENCIES = alsa-lib vibe-fm-sdk wasmtime-c-api-impl host-pkgconf

define LNP_HOST_BUILD_CMDS
	test -f $(@D)/build/gen/felucca_tables.h || { echo "lnp-host: run the generators (build/gen) first"; exit 1; }
	cd $(@D) && $(TARGET_MAKE_ENV) CC="$(TARGET_CC)" ALSA=1 SDL=0 OUT=build/linux-br \
		PKG_CONFIG="$(PKG_CONFIG_HOST_BINARY)" CFLAGS_EXTRA="$(TARGET_CFLAGS)" \
		WASMTIME=$(STAGING_DIR)/usr WASMTIME_RPATH=/usr/lib VIBE_SDK=$(VIBE_FM_SDK_DIR) sh tools/build_linux.sh
endef

define LNP_HOST_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/build/linux-br/lnp-host $(TARGET_DIR)/usr/bin/lnp-host
	$(INSTALL) -D -m 0755 $(@D)/build/linux-br/fw-host $(TARGET_DIR)/usr/bin/fw-host
	$(INSTALL) -D -m 0755 $(@D)/build/linux-br/fw-menu $(TARGET_DIR)/usr/bin/fw-menu
	$(INSTALL) -D -m 0755 $(@D)/build/linux-br/lnp-ping $(TARGET_DIR)/usr/bin/lnp-ping
	$(INSTALL) -D -m 0644 $(@D)/LICENSE $(TARGET_DIR)/usr/share/licenses/livenperf/LICENSE
	$(INSTALL) -D -m 0644 $(@D)/LICENSING.md $(TARGET_DIR)/usr/share/licenses/livenperf/LICENSING.md
	$(INSTALL) -D -m 0644 $(VIBE_FM_SDK_DIR)/sdk/LICENSE $(TARGET_DIR)/usr/share/licenses/vibe-fm-sdk/LICENSE
	$(INSTALL) -D -m 0644 $(VIBE_FM_SDK_DIR)/sdk/NOTICE $(TARGET_DIR)/usr/share/licenses/vibe-fm-sdk/NOTICE
	$(INSTALL) -D -m 0644 $(VIBE_FM_SDK_DIR)/sdk/LICENSE-FONTS $(TARGET_DIR)/usr/share/licenses/vibe-fm-sdk/LICENSE-FONTS
endef

# the editor on the box (its files: build/editor-box, web/editor/box.sh; without them there is no page to serve)
define LNP_HOST_INSTALL_WIFI
	test -f $(@D)/build/editor-box/index.html || { echo "lnp-host: no editor in build/editor-box (README.txt, Wi-Fi)"; exit 1; }
	$(INSTALL) -D -m 0755 $(@D)/build/linux-br/lnp-web $(TARGET_DIR)/usr/bin/lnp-web
	rm -rf $(TARGET_DIR)/usr/share/livenperf/editor
	mkdir -p $(TARGET_DIR)/usr/share/livenperf $(TARGET_DIR)/lib/firmware/uwe5622
	cp -R $(@D)/build/editor-box $(TARGET_DIR)/usr/share/livenperf/editor
	chmod -R u=rwX,go=rX $(TARGET_DIR)/usr/share/livenperf/editor
endef
ifeq ($(BR2_PACKAGE_LNP_WIFI),y)
LNP_HOST_POST_INSTALL_TARGET_HOOKS += LNP_HOST_INSTALL_WIFI
endif

$(eval $(generic-package))
