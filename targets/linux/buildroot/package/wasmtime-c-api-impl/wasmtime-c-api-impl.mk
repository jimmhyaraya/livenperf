################################################################################
# wasmtime-c-api-impl: libwasmtime.so and its headers (the same features as tools/build_wasmtime.sh: conf.h says which,
# and the structures follow them)
################################################################################
WASMTIME_C_API_IMPL_VERSION = 48.0.12
# (crates.io's address ends in "download": what Buildroot adds, the file's name, goes after the "?")
WASMTIME_C_API_IMPL_SITE = https://static.crates.io/crates/wasmtime-c-api-impl/$(WASMTIME_C_API_IMPL_VERSION)/download?
WASMTIME_C_API_IMPL_LICENSE = Apache-2.0 with LLVM-exception
WASMTIME_C_API_IMPL_LICENSE_FILES = VENDOR/wasmtime/LICENSE
WASMTIME_C_API_IMPL_INSTALL_STAGING = YES
WASMTIME_C_API_IMPL_REL = $(@D)/target/$(RUSTC_TARGET_NAME)/release

define WASMTIME_C_API_IMPL_BUILD_CMDS
	cd $(@D) && $(TARGET_MAKE_ENV) $(TARGET_CONFIGURE_OPTS) $(PKG_CARGO_ENV) \
		CARGO_PROFILE_RELEASE_LTO=thin CARGO_PROFILE_RELEASE_PANIC=abort CARGO_PROFILE_RELEASE_OPT_LEVEL=3 \
		cargo rustc --offline --locked --release --lib --crate-type cdylib \
		--no-default-features --features cranelift,threads,parallel-compilation,disable-logging
endef

define WASMTIME_C_API_IMPL_INSTALL_STAGING_CMDS
	mkdir -p $(STAGING_DIR)/usr/include
	cp -r $(@D)/include/* $(STAGING_DIR)/usr/include/
	cp $(WASMTIME_C_API_IMPL_REL)/build/wasmtime-c-api-impl-*/out/include/wasmtime/conf.h $(STAGING_DIR)/usr/include/wasmtime/conf.h
	$(INSTALL) -D -m 0755 $(WASMTIME_C_API_IMPL_REL)/libwasmtime_c_api.so $(STAGING_DIR)/usr/lib/libwasmtime.so
endef

define WASMTIME_C_API_IMPL_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(WASMTIME_C_API_IMPL_REL)/libwasmtime_c_api.so $(TARGET_DIR)/usr/lib/libwasmtime.so
	$(INSTALL) -D -m 0644 $(@D)/VENDOR/wasmtime/LICENSE $(TARGET_DIR)/usr/share/licenses/wasmtime/LICENSE
endef

$(eval $(cargo-package))
