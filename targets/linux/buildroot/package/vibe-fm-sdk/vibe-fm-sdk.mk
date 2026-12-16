################################################################################
# vibe-fm-sdk: sources only (lnp-host compiles the SDK's glue into itself)
################################################################################
VIBE_FM_SDK_VERSION = af3ca4e2d4ee30ed088253c0dd60cf5ebf12d324
VIBE_FM_SDK_SITE = $(call github,Vibe-FM-SDK,vibe-fm-sdk,$(VIBE_FM_SDK_VERSION))
VIBE_FM_SDK_LICENSE = Apache-2.0 (SDK), OFL-1.1 (display fonts)
VIBE_FM_SDK_LICENSE_FILES = LICENSE NOTICE
VIBE_FM_SDK_INSTALL_TARGET = NO
$(eval $(generic-package))
