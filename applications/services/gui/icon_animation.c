#include "icon_animation_i.h"
#include "icon_i.h" // IWYU pragma: keep

#include <furi.h>
#include <momentum/asset_packs_i.h>

IconAnimation* icon_animation_alloc(const Icon* icon) {
    furi_check(icon);

    IconAnimation* instance = malloc(sizeof(IconAnimation));
    // A long-lived view may outlive any number of asset-pack reloads.
    instance->icon = icon;
    instance->frame_count = icon->frame_count;
    instance->timer =
        furi_timer_alloc(icon_animation_timer_callback, FuriTimerTypePeriodic, instance);

    return instance;
}

void icon_animation_free(IconAnimation* instance) {
    furi_check(instance);

    icon_animation_stop(instance);
    furi_timer_free(instance->timer);

    free(instance);
}

void icon_animation_set_update_callback(
    IconAnimation* instance,
    IconAnimationCallback callback,
    void* context) {
    furi_check(instance);

    instance->callback = callback;
    instance->callback_context = context;
}

void icon_animation_next_frame(IconAnimation* instance) {
    furi_assert(instance);
    if(instance->frame_count) instance->frame = (instance->frame + 1) % instance->frame_count;
}

void icon_animation_timer_callback(void* context) {
    furi_assert(context);

    IconAnimation* instance = context;

    if(!instance->animating) return;

    icon_animation_next_frame(instance);
    if(instance->callback) {
        instance->callback(instance, instance->callback_context);
    }
}

uint8_t icon_animation_get_width(const IconAnimation* instance) {
    furi_check(instance);

    return asset_packs_icon_info(instance->icon).width;
}

uint8_t icon_animation_get_height(const IconAnimation* instance) {
    furi_check(instance);

    return asset_packs_icon_info(instance->icon).height;
}

void icon_animation_start(IconAnimation* instance) {
    furi_check(instance);

    if(!instance->animating) {
        const AssetIconInfo info = asset_packs_icon_info(instance->icon);
        if(!info.frame_rate || !info.frame_count) return;
        instance->frame_count = info.frame_count;
        instance->animating = true;
        const uint32_t ticks = furi_kernel_get_tick_frequency() / info.frame_rate;
        furi_check(furi_timer_start(instance->timer, MAX(ticks, 1U)) == FuriStatusOk);
    }
}

void icon_animation_stop(IconAnimation* instance) {
    furi_check(instance);

    if(instance->animating) {
        instance->animating = false;
        furi_timer_stop(instance->timer);
        instance->frame = 0;
    }
}

bool icon_animation_is_last_frame(const IconAnimation* instance) {
    furi_check(instance);

    return instance->frame_count - instance->frame <= 1;
}
