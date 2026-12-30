# Caltrain's resident Canvas archive carries the data provider and the 2D map.
# The standalone product still requires app bytecode.
ifneq ($(filter ios-app ios-hello,$(MAKECMDGOALS)),)
$(error Build the resident Canvas library separately from standalone apps)
endif
override CPPFLAGS += -DEXACT_RUST_SOURCES=1 -DEXACT_CALTRAIN=1 -DEXACT_APPLE_CANVAS=1 \
                     -DEXACT_CANVAS_DRAW=1 -DCORE_ENGINE_CANVAS_DRAW=1 -DEXACT_APP_CALLS=1 \
                     -DEXACT_CANVAS_FIELD_EVENTS=1 -DEXACT_CANVAS_MEASURE=1 -DEXACT_CANVAS_SEEK=1 \
                     -DEXACT_PAGE=1 -DEXACT_WALL_CLOCK=1 -DEXACT_LOCALIZED=1 -DEXACT_IOS_DEVELOPMENT=1
IOS_CALTRAIN := $(OUT)/ios-caltrain
IOS_CALTRAIN_APP := ../../apps/caltrain

.PHONY: ios-caltrain-lib
ios-caltrain-lib: $(LIB) $(IOS_CALTRAIN)/hello.plan $(IOS_CALTRAIN)/canvas-drawers.json

$(IOS_CALTRAIN)/hello.plan: $(EXACT_C) $(wildcard $(IOS_CALTRAIN_APP)/*.contract) $(IOS_CALTRAIN_APP)/app.json
	@mkdir -p $(@D)
	$(EXACT_C) plan ios $(IOS_CALTRAIN_APP)/app.contract $@.tmp && mv $@.tmp $@

$(IOS_CALTRAIN)/canvas-drawers.json: apple/caltrain.mk apps/caltrain-map.c
	@mkdir -p $(@D)
	printf '%s' '["map"]' > $@.tmp && mv $@.tmp $@
