// The menu's look on iOS (Theme.h): the Poppins font from src/PoppinsFont.h, the glow and the frosted glass panel.
#import "Theme.h"
#import <CoreText/CoreText.h>
#include "PoppinsFont.h"

static void RegisterFont(const unsigned char *bytes, size_t len) {
    CFDataRef data = CFDataCreate(NULL, bytes, (CFIndex)len);
    if (!data) return;
    CGDataProviderRef provider = CGDataProviderCreateWithCFData(data);
    CGFontRef font = provider ? CGFontCreateWithDataProvider(provider) : NULL;
    if (font) {
        CTFontManagerRegisterGraphicsFont(font, NULL);   // false if it's already registered: fine
        CGFontRelease(font);
    }
    if (provider) CGDataProviderRelease(provider);
    CFRelease(data);
}

UIFont *BPFont(CGFloat size, UIFontWeight weight) {
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        RegisterFont(kPoppinsRegular, sizeof kPoppinsRegular);
        RegisterFont(kPoppinsMedium, sizeof kPoppinsMedium);
        RegisterFont(kPoppinsSemiBold, sizeof kPoppinsSemiBold);
    });
    NSString *name = weight >= UIFontWeightSemibold ? @"Poppins-SemiBold" : weight >= UIFontWeightMedium ? @"Poppins-Medium" : @"Poppins-Regular";
    CGFloat s = roundf(size * 0.92f * 2) / 2;   // Poppins runs wider than the system font: a touch smaller keeps the layout
    UIFont *f = [UIFont fontWithName:name size:s];
    return f ?: [UIFont systemFontOfSize:size weight:weight];
}

void BPGlow(UIView *v, CGFloat radius, float opacity) {
    v.layer.shadowColor = BPAccent().CGColor;
    v.layer.shadowOffset = CGSizeZero;
    v.layer.shadowRadius = radius;
    v.layer.shadowOpacity = opacity;
}

void BPFrost(UIView *panel, CGFloat radius) {
    panel.backgroundColor = BPGlassColor();
    panel.layer.cornerRadius = radius;
    panel.layer.borderWidth = 1;
    panel.layer.borderColor = [BPAccent() colorWithAlphaComponent:0.35].CGColor;
    panel.clipsToBounds = NO;                        // so the glow shows; the blur and the content clip themselves
    BPGlow(panel, 16, 0.35);
    UIVisualEffectView *blur = [[UIVisualEffectView alloc] initWithEffect:[UIBlurEffect effectWithStyle:UIBlurEffectStyleDark]];
    blur.frame = panel.bounds;
    blur.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    blur.layer.cornerRadius = radius;
    blur.clipsToBounds = YES;
    blur.alpha = 0.9;
    blur.userInteractionEnabled = NO;
    [panel insertSubview:blur atIndex:0];
}

@implementation BPSwitch
- (instancetype)initWithFrame:(CGRect)frame {
    if ((self = [super initWithFrame:frame])) {
        self.onTintColor = BPAccent();
        [self addTarget:self action:@selector(syncGlow) forControlEvents:UIControlEventValueChanged];
    }
    return self;
}
- (void)setOn:(BOOL)on animated:(BOOL)animated {
    [super setOn:on animated:animated];
    [self syncGlow];
}
- (void)syncGlow { BPGlow(self, 6, self.on ? 0.6f : 0); }
@end
