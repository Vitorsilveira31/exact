use super::*;

impl VulkanAdapter {
    /// Whether single-sample pipelines can shade one fragment per 2×2 pixels.
    pub fn supports_fragment_rate_2x2(&self) -> bool {
        self.adapter.rate_2x2
    }

    /// Use a unique fragment entry for coarse shading. Other pipelines and
    /// unsupported devices retain full rate, including after device recovery.
    pub fn with_fragment_rate_2x2(
        mut self,
        entry: &'static str,
    ) -> std::result::Result<Self, String> {
        Rc::get_mut(&mut self.instance)
            .ok_or("rate selection requires an unshared adapter")?
            .rate_entry = Some(entry);
        Ok(self)
    }
}

impl Context {
    pub(crate) fn rate_entry(&self) -> Option<&'static str> {
        self.instance.rate_entry.filter(|_| self.rate_2x2)
    }
}

pub(super) fn supports_2x2(instance: &Instance, physical: vk::PhysicalDevice) -> bool {
    let api = khr::fragment_shading_rate::Instance::new(&instance._entry, &instance.raw);
    let query = api.fp().get_physical_device_fragment_shading_rates_khr;
    let mut count = 0;
    // SAFETY: The instance owns the physical device and advertises the extension.
    // The second call receives count initialized structures with empty chains.
    unsafe {
        if query(physical, &mut count, std::ptr::null_mut()) != vk::Result::SUCCESS || count == 0 {
            return false;
        }
        let mut rates = vec![vk::PhysicalDeviceFragmentShadingRateKHR::default(); count as usize];
        query(physical, &mut count, rates.as_mut_ptr()) == vk::Result::SUCCESS
            && crate::rate::supported(&rates[..count as usize])
    }
}
