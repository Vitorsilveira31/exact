use super::*;

#[test]
fn sounds_share_wav_fixtures_with_android() {
    let cases: serde_json::Value =
        serde_json::from_str(include_str!("../tests/fixtures/sounds.json")).unwrap();
    for case in cases.as_array().unwrap() {
        let hex = case["hex"].as_str().unwrap();
        let bytes: Vec<u8> = (0..hex.len())
            .step_by(2)
            .map(|i| u8::from_str_radix(&hex[i..i + 2], 16).unwrap())
            .collect();
        let result = parse(&bytes);
        if let Some(frames) = case["frames"].as_u64() {
            assert_eq!(
                result.unwrap(),
                Wav {
                    frames: frames as u32,
                    rate: case["rate"].as_u64().unwrap() as u32,
                    channels: case["channels"].as_u64().unwrap() as u8,
                },
                "{}",
                case["name"]
            );
        } else {
            assert!(result.is_err(), "{}: {result:?}", case["name"]);
        }
    }
}
