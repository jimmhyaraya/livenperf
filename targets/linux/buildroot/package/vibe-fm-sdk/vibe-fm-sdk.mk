################################################################################
# vibe-fm-sdk: sources only (lnp-host compiles the SDK's glue, sdk/src, into itself)
#
# The SDK's repository also holds its emulator (emulator/), which is "All rights reserved" and may not be
# redistributed. So this package's tarball is NOT copied by legal-info (REDISTRIBUTE = NO). Instead legal-info gets
# sdk/ alone (the Apache-2.0 code compiled into lnp-host, its headers and licence files: the GPL's corresponding
# source of the image), as vibe-fm-sdk-sdk-<version>.tar.gz. Its LICENSE, NOTICE and font licence are also installed
# in /usr/share/licenses/vibe-fm-sdk (lnp-host.mk).
################################################################################
VIBE_FM_SDK_VERSION = af3ca4e2d4ee30ed088253c0dd60cf5ebf12d324
VIBE_FM_SDK_SITE = $(call github,Vibe-FM-SDK,vibe-fm-sdk,$(VIBE_FM_SDK_VERSION))
VIBE_FM_SDK_LICENSE = Apache-2.0 (sdk/), OFL-1.1 (display fonts); emulator/ proprietary (not used, not redistributed)
VIBE_FM_SDK_LICENSE_FILES = sdk/LICENSE sdk/NOTICE sdk/LICENSE-FONTS
VIBE_FM_SDK_REDISTRIBUTE = NO
VIBE_FM_SDK_INSTALL_TARGET = NO

define VIBE_FM_SDK_LEGAL_INFO_SDK_ONLY
	mkdir -p $(VIBE_FM_SDK_REDIST_SOURCES_DIR)
	tar -C $(VIBE_FM_SDK_DIR) --owner=0 --group=0 --numeric-owner -czf \
		$(VIBE_FM_SDK_REDIST_SOURCES_DIR)/vibe-fm-sdk-sdk-$(VIBE_FM_SDK_VERSION).tar.gz sdk
endef
VIBE_FM_SDK_POST_LEGAL_INFO_HOOKS += VIBE_FM_SDK_LEGAL_INFO_SDK_ONLY
$(eval $(generic-package))
