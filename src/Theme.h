// The menu's look on iOS ("frosted glass", from nickbly.com/Portfolio): Poppins type, cyan #00aced on dark
// frosted glass with a soft cyan glow. Menu.mm, OilUI.mm and MenuButton.mm draw with these; android/.../UiKit.java
// has the same values.
#import <UIKit/UIKit.h>

static inline UIColor *BPAccent(void) { return [UIColor colorWithRed:0 green:172 / 255.0 blue:237 / 255.0 alpha:1]; }       // #00aced
static inline UIColor *BPAccentDeep(void) { return [UIColor colorWithRed:13 / 255.0 green:150 / 255.0 blue:224 / 255.0 alpha:1]; }   // #0d96e0
static inline UIColor *BPCardColor(void) { return [UIColor colorWithWhite:1 alpha:0.10]; }    // a card on the glass
static inline UIColor *BPGlassColor(void) { return [UIColor colorWithRed:18 / 255.0 green:18 / 255.0 blue:18 / 255.0 alpha:0.55]; }

UIFont *BPFont(CGFloat size, UIFontWeight weight);   // Poppins (Regular / Medium / SemiBold); the system font if it can't load
void BPGlow(UIView *v, CGFloat radius, float opacity);   // a cyan glow around a view (opacity 0: none)
void BPFrost(UIView *panel, CGFloat radius);        // the frosted glass panel: blur behind, cyan edge, glow

// A switch that glows cyan while it's on
@interface BPSwitch : UISwitch
@end
