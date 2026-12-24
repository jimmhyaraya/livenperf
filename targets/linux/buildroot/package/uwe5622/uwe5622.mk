################################################################################
# uwe5622: the board's Wi-Fi chip (GPL-2.0, Armbian's; README.txt, "Wi-Fi"). Its Bluetooth is left out.
################################################################################
UWE5622_VERSION = 42f2b31c8e10364213c3b284f87e8ae0fe70dd39
UWE5622_SITE = $(call github,armbian,uwe5622,$(UWE5622_VERSION))
UWE5622_LICENSE = GPL-2.0
# Its sources carry the maker's closed firmware too (unisocwcn/fw/*.hex, unused here): never handed out with ours. Giving the
# image to somebody else: these sources without that folder (the GPL's part), beside legal-info.
UWE5622_REDISTRIBUTE = NO
define UWE5622_DROP_FIRMWARE
	rm -f $(@D)/unisocwcn/fw/*.hex
endef
UWE5622_POST_EXTRACT_HOOKS += UWE5622_DROP_FIRMWARE
UWE5622_MODULE_MAKE_OPTS = CONFIG_AW_WIFI_DEVICE_UWE5622=y CONFIG_WLAN_UWE5622=m

$(eval $(kernel-module))
$(eval $(generic-package))
