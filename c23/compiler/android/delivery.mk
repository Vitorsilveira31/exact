# Only the optional signed-update library exports DeliveryNative. The APK's
# engine binds the release to an app handle in libexact_android.so.
ANDROID_DELIVERY_MAP := $(DIR)/delivery/android/exports.map
ANDROID_DELIVERY_JNI := $(DIR)/delivery/android/jni.o

.PHONY: android-delivery
android-delivery: $(DIR)/libexact_delivery.so
all: android-delivery

$(ANDROID_DELIVERY_MAP): android/delivery.mk
	@mkdir -p $(@D)
	@printf '%s\n' '{ global: Java_exact_android_DeliveryNative_*; local: *; };' > $@

$(DIR)/libexact_delivery.so: $(ANDROID_DELIVERY_JNI) $(LIB) $(SODIUM_PREFIX)/lib/libsodium.a $(ANDROID_DELIVERY_MAP)
	$(CC) -shared -Wl,--gc-sections,--no-undefined,-z,max-page-size=16384 \
	    -Wl,--version-script=$(ANDROID_DELIVERY_MAP),-soname,libexact_delivery.so \
	    $(filter %.o %.a,$^) -lm -o $@
