// modules/schema/src/../../packages/maps/src/schema.rs
#include "modules.h"

// schema.rs:83-83
static uint8_t MAPS_LAYERS_BYTES[] = {
#embed "../../../modules/packages/maps/swift/MapLayers.swift"
};
const struct u8_list MAPS_LAYERS = {MAPS_LAYERS_BYTES, sizeof MAPS_LAYERS_BYTES};

// schema.rs:84-84
static uint8_t MAPS_SWIFT_BYTES[] = {
#embed "../../../modules/packages/maps/swift/MapProvider.swift"
};
const struct u8_list MAPS_SWIFT = {MAPS_SWIFT_BYTES, sizeof MAPS_SWIFT_BYTES};
