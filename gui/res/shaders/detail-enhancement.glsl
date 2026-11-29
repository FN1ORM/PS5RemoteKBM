// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
//!HOOK LUMA
//!BIND HOOKED
//!DESC KeyStream enhanced detail
//!COMPONENTS 1

vec4 hook()
{
    float center = HOOKED_texOff(vec2(0, 0)).r;
    float left = HOOKED_texOff(vec2(-1, 0)).r;
    float right = HOOKED_texOff(vec2(1, 0)).r;
    float up = HOOKED_texOff(vec2(0, -1)).r;
    float down = HOOKED_texOff(vec2(0, 1)).r;

    // Sharpen luma with limited gain and keep output within the local range.
    float low = min(center, min(min(left, right), min(up, down)));
    float high = max(center, max(max(left, right), max(up, down)));
    float detail = center - (left + right + up + down) * 0.25;
    float amount = 0.5 * smoothstep(0.012, 0.08, high - low);
    float sharpened = center + clamp(detail * amount, -0.035, 0.035);
    return vec4(clamp(sharpened, low, high), 0.0, 0.0, 1.0);
}
