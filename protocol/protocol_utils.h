#ifndef CONTROLPANELFIRMWARE_PROTOCOL_UTILS_H
#define CONTROLPANELFIRMWARE_PROTOCOL_UTILS_H

#define StyleKeys_SpecialStyleKeyMin        StyleKeys_MIN
#define StyleKeys_SpecialStyleKeyMax        StyleKeys_ConsiderScale
#define StyleKeys_NumberStyleKeyMin         (StyleKeys_SpecialStyleKeyMax+1)
#define StyleKeys_NumberStyleKeyMax         StyleKeys_BackgroundGradRadialEndRadius
#define StyleKeys_ColorOpacityStyleKeyMin   (StyleKeys_NumberStyleKeyMax+1)
#define StyleKeys_ColorOpacityStyleKeyMax   StyleKeys_ImageRecolor
#define StyleKeys_Number16StyleKeyMin       (StyleKeys_ColorOpacityStyleKeyMax+1)
#define StyleKeys_Number16StyleKeyMax       StyleKeys_BackgroundGradConicalEndAngle
#define StyleKeys_ByteStyleKeyMin           (StyleKeys_Number16StyleKeyMax+1)
#define StyleKeys_ByteStyleKeyMax           StyleKeys_ImageOpacity
#define StyleKeys_NonTypeStyleKeyMin        (StyleKeys_ByteStyleKeyMax+1)
#define StyleKeys_NonTypeStyleKeyMax        StyleKeys_MAX

#endif //CONTROLPANELFIRMWARE_PROTOCOL_UTILS_H