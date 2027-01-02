# SPDX-License-Identifier: Apache-2.0

# Left behind by vendorsetup.sh when a ROM patch did not apply.
ifneq ($(wildcard device/xiaomi/piano-patches/.incomplete),)
$(error piano: ROM patches are incomplete. Source build/envsetup.sh again and fix its errors)
endif
