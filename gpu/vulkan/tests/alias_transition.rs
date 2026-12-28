#[path = "../src/hazards/initial.rs"]
mod initial;

use ash::vk::{
    AccessFlags2 as Access, Image, ImageLayout, ImageSubresourceRange, PipelineStageFlags2 as Stage,
};

#[test]
fn only_reused_images_chain_the_initial_transition_to_the_previous_use() {
    let range = ImageSubresourceRange::default()
        .level_count(1)
        .layer_count(1);
    for (reused, stages, access) in [
        (true, Stage::ALL_TRANSFER, Access::TRANSFER_WRITE),
        (false, Stage::NONE, Access::NONE),
    ] {
        let barrier = initial::initial_transition(Image::null(), range, reused);
        assert_eq!(barrier.old_layout, ImageLayout::UNDEFINED);
        assert_eq!(barrier.new_layout, ImageLayout::TRANSFER_DST_OPTIMAL);
        assert_eq!(barrier.src_stage_mask, stages);
        assert_eq!(barrier.src_access_mask, access);
        assert_eq!(barrier.dst_stage_mask, Stage::ALL_TRANSFER);
        assert_eq!(barrier.dst_access_mask, Access::TRANSFER_WRITE);
    }
}
