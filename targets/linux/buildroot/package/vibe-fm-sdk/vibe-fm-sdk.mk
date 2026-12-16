################################################################################
# vibe-fm-sdk: sources only (lnp-host compiles the SDK's glue, sdk/src, into itself)
#
# The SDK's repository also holds its emulator (emulator/), which is "All rights reserved" and may not be
# redistributed. So this package's tarball is NOT copied by legal-info (REDISTRIBUTE = NO): only its licence files
# are. The Apache-2.0 code that goes into the image is listed with lnp-host, and its LICENSE, NOTICE and font
# licence are installed in /usr/share/licenses/vibe-fm-sdk (lnp-host.mk).
################################################################################
VIBE_FM_SDK_VERSION = af3ca4e2d4ee30ed088253c0dd60cf5ebf12d324
VIBE_FM_SDK_SITE = $(call github,Vibe-FM-SDK,vibe-fm-sdk,$(VIBE_FM_SDK_VERSION))
VIBE_FM_SDK_LICENSE = Apache-2.0 (sdk/), OFL-1.1 (display fonts); emulator/ proprietary (not used, not redistributed)
VIBE_FM_SDK_LICENSE_FILES = sdk/LICENSE sdk/NOTICE sdk/LICENSE-FONTS
VIBE_FM_SDK_REDISTRIBUTE = NO
VIBE_FM_SDK_INSTALL_TARGET = NO
$(eval $(generic-package))
