//! The car screens that `app.json` declares for Android.

use super::Manifest;

/// `host.android.carAppService`.
pub struct CarAppService {
    /// The class that creates the car screens.
    pub name: String,
    /// The last part of `androidx.car.app.category.<name>`.
    pub category: String,
    /// `androidx.car.app.minCarApiLevel`.
    pub min_api_level: u64,
}

impl Manifest {
    /// The declared service. The schema has checked its fields.
    pub fn car_app_service(&self) -> Option<CarAppService> {
        let row = &self.json["host"]["android"]["carAppService"];
        Some(CarAppService {
            name: row["name"].as_str()?.into(),
            category: row["category"].as_str()?.into(),
            min_api_level: row["minCarApiLevel"].as_u64()?,
        })
    }
}
