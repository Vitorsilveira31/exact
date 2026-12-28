//! What a program reads from a gesture and writes to its property.

use crate::gesture::program::InputChannel;
use crate::gesture::types::GesturePayload;
use crate::property::{Property, Value};

pub(super) fn extract_channel_input(
    channel: InputChannel,
    property: Property,
    payload: GesturePayload,
) -> [f64; 2] {
    match (channel, payload) {
        (InputChannel::PanX, GesturePayload::Pan { translation, .. }) => [translation[0], 0.0],
        (InputChannel::PanY, GesturePayload::Pan { translation, .. }) => [translation[1], 0.0],
        (InputChannel::PanXY, GesturePayload::Pan { translation, .. }) => translation,
        (InputChannel::PinchScale, GesturePayload::Pinch { scale, .. }) => [scale - 1.0, 0.0],
        (InputChannel::RotateRadians, GesturePayload::Rotate { rotation_rad, .. }) => {
            let v = if property == Property::Rotate {
                rotation_rad * (180.0 / std::f64::consts::PI)
            } else {
                rotation_rad
            };
            [v, 0.0]
        }
        _ => [0.0, 0.0],
    }
}

pub(super) fn read_bound_scalar(property: Property, channel: InputChannel, value: Value) -> f64 {
    if property == Property::Translate && channel == InputChannel::PanY {
        value.y
    } else {
        value.x
    }
}

pub(super) fn patch_bound_scalar(
    property: Property,
    channel: InputChannel,
    base: Value,
    scalar: f64,
) -> Value {
    match (property, channel) {
        (Property::Translate, InputChannel::PanY) => Value::four(base.x, scalar, base.z, base.w),
        (Property::Translate, _) => Value::four(scalar, base.y, base.z, base.w),
        _ => Value::scalar(scalar),
    }
}
