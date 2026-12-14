#import <UIKit/UIKit.h>
#import <UIKit/UIGestureRecognizerSubclass.h>
#import <AVFoundation/AVFoundation.h>
#import <PhotosUI/PhotosUI.h>
#import <CoreImage/CoreImage.h>
#import <objc/runtime.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>
#import <PDFKit/PDFKit.h>
#import "Theme.h"
#import "BFShared.h"
#include "QuickBar.h"
#include <string>
#include <vector>
#include "KegelParse.h"

// Custom oil patterns
// -------------------
// A pattern is what you'd program into a real Kegel lane machine: forward and reverse load steps
// (start board, stop board, loads, speed). The game's own Kegel engine turns it into oil (Game.mm,
// "Oil"), so custom patterns behave exactly like the built-in ones. Saved in NSUserDefaults and
// shared as a QR code or text code: "BJBOIL1:" + base64url(zlib(JSON)).

static NSString *const kPatternsKey = @"BowlingPlus.oilPatterns";
static NSString *const kActiveKey = @"BowlingPlus.oilActive";
static NSString *const kCodePrefix = @"BJBOIL1:";

// The game side's oil engine (src/shared/OilLibrary.inc) with Foundation values: nil fwd and rev = the game's own pattern
static NSDictionary *OilCompute(int base, NSArray *fwd, NSArray *rev, int drop, BOOL exact, int feet, BOOL precise) {
    Json f = JsonOfNS(fwd), r = JsonOfNS(rev);
    return NSOfJson(BFOilCompute(base, fwd ? &f : nullptr, rev ? &r : nullptr, drop, exact, feet, precise));
}

// The game's own patterns: [{index, name, feet, ml}]
static NSArray<NSDictionary *> *OilBuiltins(void) { return NSOfJson(BFOilBuiltins()) ?: @[]; }

#pragma mark - theme (dark panels, the game's yellow tabs, the menu's cyan buttons and Poppins type)

static UIColor *OAccent(void) { return BPAccent(); }   // the menu's cyan (Theme.h)
static UIColor *OYellow(void) { return [UIColor colorWithRed:1.0 green:0.80 blue:0.24 alpha:1]; }
static UIColor *OPanel(void) { return [UIColor colorWithRed:0.08 green:0.09 blue:0.11 alpha:0.97]; }
static UIColor *ODim(CGFloat a) { return [UIColor colorWithWhite:1 alpha:a]; }
static UIFont *OFont(CGFloat size, UIFontWeight w) { return BPFont(size, w); }   // Poppins, like the menu

static UIWindow *OHostWindow(void) {
    UIWindow *fallback = nil;
    for (UIScene *scene in [UIApplication sharedApplication].connectedScenes) {
        if (![scene isKindOfClass:[UIWindowScene class]]) continue;
        for (UIWindow *w in ((UIWindowScene *)scene).windows) {
            if (w.windowLevel > UIWindowLevelAlert) continue;      // our presenter window
            if (w.isKeyWindow) return w;
            if (!fallback && !w.hidden) fallback = w;
        }
    }
    return fallback;
}

static UIViewController *OTopController(void) {
    UIViewController *vc = OHostWindow().rootViewController;
    while (vc.presentedViewController) vc = vc.presentedViewController;
    return vc;
}

static UILabel *OLabel(NSString *text, CGFloat size, UIFontWeight w, UIColor *color) {
    UILabel *l = [UILabel new];
    l.text = text;
    l.font = OFont(size, w);
    l.textColor = color;
    l.numberOfLines = 0;
    return l;
}

static UIButton *OButton(NSString *title, BOOL filled, id target, SEL action) {
    UIButton *b = [UIButton buttonWithType:UIButtonTypeSystem];
    [b setTitle:title forState:UIControlStateNormal];
    [b setTitleColor:filled ? [UIColor colorWithWhite:0.08 alpha:1] : UIColor.whiteColor forState:UIControlStateNormal];
    b.titleLabel.font = OFont(15, UIFontWeightBold);
    b.titleLabel.adjustsFontSizeToFitWidth = YES;
    b.backgroundColor = filled ? OYellow() : ODim(0.12);
    b.layer.cornerRadius = 12;
    b.contentEdgeInsets = UIEdgeInsetsMake(11, 14, 11, 14);
    if (target && action) [b addTarget:target action:action forControlEvents:UIControlEventTouchUpInside];
    return b;
}

static UIStackView *OStack(NSArray<UIView *> *views, UILayoutConstraintAxis axis, CGFloat spacing) {
    UIStackView *s = [[UIStackView alloc] initWithArrangedSubviews:views ?: @[]];
    s.axis = axis;
    s.spacing = spacing;
    if (axis == UILayoutConstraintAxisHorizontal) s.alignment = UIStackViewAlignmentCenter;
    return s;
}

static UIView *OCard(void) {
    UIView *c = [UIView new];
    c.translatesAutoresizingMaskIntoConstraints = NO;
    c.backgroundColor = OPanel();
    c.layer.cornerRadius = 22;
    c.layer.borderWidth = 1;
    c.layer.borderColor = ODim(0.08).CGColor;
    c.clipsToBounds = YES;
    return c;
}

// a full-window dimmed layer with a scrolling card; returns the card's content stack. menu: the BowlingPlus menu's
// look (frosted glass with a cyan edge and glow, Theme.h) rather than the oil editor's dark panel
static UIStackView *OSheetLook(UIView **overlayOut, UIView **cardOut, BOOL top, BOOL menu) {
    UIWindow *w = OHostWindow();
    UIView *overlay = [[UIView alloc] initWithFrame:w.bounds];
    overlay.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    overlay.backgroundColor = [UIColor colorWithWhite:0 alpha:menu ? 0.45 : 0.5];
    UIView *card = OCard();
    if (menu) {
        card.layer.borderWidth = 0;
        BPFrost(card, 20);                           // (doesn't clip, for its glow: the scroll clips instead)
    }
    [overlay addSubview:card];
    UIScrollView *scroll = [UIScrollView new];
    scroll.translatesAutoresizingMaskIntoConstraints = NO;
    if (menu) { scroll.layer.cornerRadius = 20; scroll.clipsToBounds = YES; }
    scroll.keyboardDismissMode = UIScrollViewKeyboardDismissModeInteractive;
    scroll.alwaysBounceVertical = YES;
    [card addSubview:scroll];
    UIStackView *stack = OStack(nil, UILayoutConstraintAxisVertical, 12);
    stack.translatesAutoresizingMaskIntoConstraints = NO;
    stack.layoutMargins = UIEdgeInsetsMake(16, 16, 18, 16);
    stack.layoutMarginsRelativeArrangement = YES;
    [scroll addSubview:stack];
    CGFloat width = MAX(280, MIN(430, w.bounds.size.width - 16));
    NSLayoutConstraint *fit = [scroll.heightAnchor constraintEqualToAnchor:stack.heightAnchor];
    fit.priority = UILayoutPriorityDefaultLow;
    [NSLayoutConstraint activateConstraints:@[
        [card.centerXAnchor constraintEqualToAnchor:overlay.centerXAnchor],
        [card.widthAnchor constraintEqualToConstant:width],
        top ? [card.topAnchor constraintEqualToAnchor:overlay.safeAreaLayoutGuide.topAnchor constant:6]
            : [card.centerYAnchor constraintEqualToAnchor:overlay.centerYAnchor],
        [card.heightAnchor constraintLessThanOrEqualToAnchor:overlay.safeAreaLayoutGuide.heightAnchor constant:-12],
        [scroll.topAnchor constraintEqualToAnchor:card.topAnchor],
        [scroll.bottomAnchor constraintEqualToAnchor:card.bottomAnchor],
        [scroll.leadingAnchor constraintEqualToAnchor:card.leadingAnchor],
        [scroll.trailingAnchor constraintEqualToAnchor:card.trailingAnchor],
        [stack.topAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.topAnchor],
        [stack.bottomAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.bottomAnchor],
        [stack.leadingAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.leadingAnchor],
        [stack.trailingAnchor constraintEqualToAnchor:scroll.contentLayoutGuide.trailingAnchor],
        [stack.widthAnchor constraintEqualToAnchor:scroll.frameLayoutGuide.widthAnchor],
        fit,
    ]];
    if (overlayOut) *overlayOut = overlay;
    if (cardOut) *cardOut = card;
    return stack;
}
static UIStackView *OSheet(UIView **overlayOut, UIView **cardOut, BOOL top) { return OSheetLook(overlayOut, cardOut, top, NO); }

static void OPresent(UIView *overlay, UIView *card, BOOL fromTop) {
    UIWindow *w = OHostWindow();
    if (!w) return;
    overlay.frame = w.bounds;
    [w addSubview:overlay];
    [overlay layoutIfNeeded];
    overlay.alpha = 0;
    card.transform = CGAffineTransformMakeTranslation(0, fromTop ? -40 : 30);
    [UIView animateWithDuration:0.22 delay:0 usingSpringWithDamping:0.9 initialSpringVelocity:0 options:0 animations:^{
        overlay.alpha = 1;
        card.transform = CGAffineTransformIdentity;
    } completion:nil];
}

static void ODismiss(UIView *overlay) {
    [UIView animateWithDuration:0.16 animations:^{ overlay.alpha = 0; } completion:^(BOOL f) { [overlay removeFromSuperview]; }];
}

static void OToast(NSString *text) {
    UIWindow *w = OHostWindow();
    if (!w) return;
    UILabel *l = OLabel(text, 14, UIFontWeightSemibold, UIColor.whiteColor);
    l.textAlignment = NSTextAlignmentCenter;
    l.backgroundColor = [UIColor colorWithWhite:0.05 alpha:0.92];
    l.layer.cornerRadius = 12;
    l.clipsToBounds = YES;
    l.translatesAutoresizingMaskIntoConstraints = NO;
    [w addSubview:l];
    [NSLayoutConstraint activateConstraints:@[
        [l.centerXAnchor constraintEqualToAnchor:w.centerXAnchor],
        [l.bottomAnchor constraintEqualToAnchor:w.safeAreaLayoutGuide.bottomAnchor constant:-24],
        [l.widthAnchor constraintLessThanOrEqualToAnchor:w.widthAnchor constant:-40],
        [l.heightAnchor constraintGreaterThanOrEqualToConstant:40],
    ]];
    l.text = [NSString stringWithFormat:@"   %@   ", text];
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(2.2 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
        [UIView animateWithDuration:0.2 animations:^{ l.alpha = 0; } completion:^(BOOL f) { [l removeFromSuperview]; }];
    });
}

#pragma mark - our own choice panel (iOS pop-up menus don't open inside the game)

// The menu's pieces for its pop-ups (Menu.mm draws the same): a cyan pill (filled: the current or main choice), the
// grey pill Cancel, a title, a dim line under it and a dark rounded text box.
static UIButton *OMenuButton(NSString *title, BOOL filled) {
    UIButton *b = [UIButton buttonWithType:UIButtonTypeSystem];
    [b setTitle:title forState:UIControlStateNormal];
    [b setTitleColor:filled ? UIColor.whiteColor : OAccent() forState:UIControlStateNormal];
    b.titleLabel.font = OFont(15, UIFontWeightSemibold);
    b.titleLabel.adjustsFontSizeToFitWidth = YES;
    b.titleLabel.minimumScaleFactor = 0.7;
    b.backgroundColor = filled ? OAccent() : UIColor.clearColor;
    b.layer.cornerRadius = 20;
    b.layer.borderWidth = filled ? 0 : 1;
    b.layer.borderColor = OAccent().CGColor;
    if (filled) BPGlow(b, 8, 0.5);
    b.contentEdgeInsets = UIEdgeInsetsMake(10, 16, 10, 16);
    return b;
}
static UIButton *OMenuCancel(NSString *title) {
    UIButton *b = [UIButton buttonWithType:UIButtonTypeSystem];
    [b setTitle:title forState:UIControlStateNormal];
    [b setTitleColor:UIColor.whiteColor forState:UIControlStateNormal];
    b.titleLabel.font = OFont(15, UIFontWeightSemibold);
    b.backgroundColor = ODim(0.1);
    b.layer.cornerRadius = 20;
    b.contentEdgeInsets = UIEdgeInsetsMake(10, 16, 10, 16);
    return b;
}
static void OMenuHeader(UIStackView *stack, NSString *title, NSString *subtitle) {
    UILabel *t = OLabel(title, 19, UIFontWeightSemibold, UIColor.whiteColor);
    t.textAlignment = NSTextAlignmentCenter;
    [stack addArrangedSubview:t];
    if (subtitle.length) {
        UILabel *s = OLabel(subtitle, 12, UIFontWeightRegular, ODim(0.6));
        s.textAlignment = NSTextAlignmentCenter;
        [stack addArrangedSubview:s];
    }
}
static UITextField *OMenuField(NSString *placeholder, NSString *text) {
    UITextField *f = [UITextField new];
    f.text = text ?: @"";
    f.attributedPlaceholder = [[NSAttributedString alloc] initWithString:placeholder ?: @"" attributes:@{ NSForegroundColorAttributeName: ODim(0.35) }];
    f.font = OFont(16, UIFontWeightRegular);
    f.textColor = UIColor.whiteColor;
    f.backgroundColor = [UIColor colorWithWhite:0 alpha:0.3];
    f.layer.cornerRadius = 20;
    f.layer.borderWidth = 1;
    f.layer.borderColor = ODim(0.15).CGColor;
    f.leftView = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 14, 10)];
    f.leftViewMode = UITextFieldViewModeAlways;
    f.clearButtonMode = UITextFieldViewModeWhileEditing;
    f.autocorrectionType = UITextAutocorrectionTypeNo;
    f.keyboardAppearance = UIKeyboardAppearanceDark;
    [f.heightAnchor constraintEqualToConstant:44].active = YES;
    return f;
}

// items: [{title, action (block), primary?, destructive?, confirm? (second tap needed)}]. menu: the menu's look.
static void OChooseLook(NSString *title, NSString *subtitle, NSArray<NSDictionary *> *items, BOOL menu) {
    UIView *overlay, *card;
    UIStackView *stack = OSheetLook(&overlay, &card, NO, menu);
    if (!overlay) return;
    if (menu) OMenuHeader(stack, title, subtitle);
    else {
        [stack addArrangedSubview:OLabel(title, 19, UIFontWeightHeavy, UIColor.whiteColor)];
        if (subtitle.length) [stack addArrangedSubview:OLabel(subtitle, 12, UIFontWeightRegular, ODim(0.55))];
    }
    __weak UIView *weakOverlay = overlay;
    for (NSDictionary *it in items) {
        BOOL primary = [it[@"primary"] boolValue], destructive = [it[@"destructive"] boolValue];
        UIButton *b = menu ? OMenuButton(it[@"title"], primary) : OButton(it[@"title"], primary, nil, nil);
        if (!menu) b.contentHorizontalAlignment = UIControlContentHorizontalAlignmentLeft;
        if (destructive) {
            UIColor *red = [UIColor colorWithRed:1 green:0.4 blue:0.35 alpha:1];
            [b setTitleColor:red forState:UIControlStateNormal];
            if (menu) b.layer.borderColor = red.CGColor;
        }
        void (^action)(void) = it[@"action"];
        BOOL confirm = [it[@"confirm"] boolValue];
        __block BOOL armed = NO;
        __weak UIButton *wb = b;
        [b addAction:[UIAction actionWithHandler:^(UIAction *a) {
            if (confirm && !armed) {               // a second tap confirms (no system alert needed)
                armed = YES;
                [wb setTitle:@"Tap again to confirm" forState:UIControlStateNormal];
                return;
            }
            ODismiss(weakOverlay);
            if (action) action();
        }] forControlEvents:UIControlEventTouchUpInside];
        [stack addArrangedSubview:b];
    }
    NSString *cancelTitle = items.count ? @"Cancel" : @"OK";
    UIButton *cancel = menu ? OMenuCancel(cancelTitle) : OButton(cancelTitle, NO, nil, nil);
    [cancel addAction:[UIAction actionWithHandler:^(UIAction *a) { ODismiss(weakOverlay); }] forControlEvents:UIControlEventTouchUpInside];
    [stack addArrangedSubview:cancel];
    OPresent(overlay, card, NO);
}
static void OChoose(NSString *title, NSString *subtitle, NSArray<NSDictionary *> *items) { OChooseLook(title, subtitle, items, NO); }

// For the menu (Menu.mm): a list of choices on our own panel in the menu's look, the current one filled and ticked
void BFShowChoices(NSString *title, NSString *subtitle, NSArray<NSString *> *titles, NSInteger current, void (^picked)(NSInteger index)) {
    NSMutableArray *items = [NSMutableArray array];
    for (NSInteger i = 0; i < (NSInteger)titles.count; i++) {
        NSString *t = i == current ? [titles[i] stringByAppendingString:@"  ✓"] : titles[i];
        [items addObject:@{ @"title": t, @"primary": @(i == current), @"action": ^{ if (picked) picked(i); } }];
    }
    OChooseLook(title, subtitle, items, YES);
}

static void OMenuSetFilled(UIButton *b, BOOL filled);   // (below, with the drill screen)

// For the menu (Menu.mm): pick up to max of a list (a rack preset's balls), each a pill that fills when picked, with a
// dim line under its title; Save gives the picked indexes in list order. items: [{title, sub, on}].
void BFShowPick(NSString *title, NSString *subtitle, NSArray<NSDictionary *> *items, NSInteger max, void (^done)(NSArray<NSNumber *> *picked)) {
    UIView *overlay, *card;
    UIStackView *stack = OSheetLook(&overlay, &card, NO, YES);
    if (!overlay) return;
    OMenuHeader(stack, title, subtitle);
    __weak UIView *weakOverlay = overlay;
    NSMutableArray<NSNumber *> *picked = [NSMutableArray array];
    for (NSInteger i = 0; i < (NSInteger)items.count; i++) if ([items[i][@"on"] boolValue] && (NSInteger)picked.count < max) [picked addObject:@(i)];
    UILabel *count = OLabel(@"", 12, UIFontWeightRegular, ODim(0.6));
    count.textAlignment = NSTextAlignmentCenter;
    [stack addArrangedSubview:count];
    NSMutableArray<UIButton *> *buttons = [NSMutableArray array];
    void (^show)(void) = ^{
        for (NSInteger i = 0; i < (NSInteger)buttons.count; i++) OMenuSetFilled(buttons[i], [picked containsObject:@(i)]);
        count.text = [NSString stringWithFormat:@"%lu of %ld picked", (unsigned long)picked.count, (long)max];
    };
    for (NSInteger i = 0; i < (NSInteger)items.count; i++) {
        NSString *t = items[i][@"title"] ?: @"", *sub = items[i][@"sub"];
        UIButton *b = OMenuButton(sub.length ? [NSString stringWithFormat:@"%@\n%@", t, sub] : t, NO);
        b.titleLabel.numberOfLines = 2;
        b.titleLabel.textAlignment = NSTextAlignmentCenter;
        [b addAction:[UIAction actionWithHandler:^(UIAction *a) {
            if ([picked containsObject:@(i)]) [picked removeObject:@(i)];
            else if ((NSInteger)picked.count < max) [picked addObject:@(i)];
            show();
        }] forControlEvents:UIControlEventTouchUpInside];
        [buttons addObject:b];
        [stack addArrangedSubview:b];
    }
    show();
    UIButton *save = OMenuButton(@"Save", YES);
    [save addAction:[UIAction actionWithHandler:^(UIAction *a) {
        ODismiss(weakOverlay);
        if (done) done([picked sortedArrayUsingSelector:@selector(compare:)]);
    }] forControlEvents:UIControlEventTouchUpInside];
    UIButton *cancel = OMenuCancel(@"Cancel");
    [cancel addAction:[UIAction actionWithHandler:^(UIAction *a) { ODismiss(weakOverlay); }] forControlEvents:UIControlEventTouchUpInside];
    [stack addArrangedSubview:save];
    [stack addArrangedSubview:cancel];
    OPresent(overlay, card, NO);
}

// For the menu (Menu.mm): a question in the menu's look, its one action (a cyan pill) and Cancel; with no action
// title, just a message and OK.
void BFConfirm(NSString *title, NSString *message, NSString *actionTitle, void (^action)(void)) {
    NSArray *items = actionTitle.length ? @[ @{ @"title": actionTitle, @"primary": @YES, @"action": action ?: ^{} } ] : @[];
    OChooseLook(title, message, items, YES);
}

// ---- the drill screen (BFShowDrill): a custom ball's design under the game's finger holes and pin (BallDrill.h, the
// work kept in CustomBalls.inc until Save)

// A pill's look switched between filled (the current choice) and outlined.
static void OMenuSetFilled(UIButton *b, BOOL filled) {
    [b setTitleColor:filled ? UIColor.whiteColor : OAccent() forState:UIControlStateNormal];
    b.backgroundColor = filled ? OAccent() : UIColor.clearColor;
    b.layer.borderWidth = filled ? 0 : 1;
    if (filled) BPGlow(b, 8, 0.5); else b.layer.shadowOpacity = 0;
}

static NSDictionary *ODict(const Str &json) {
    NSData *d = [[NSString stringWithUTF8String:json.c_str()] dataUsingEncoding:NSUTF8StringEncoding];
    id o = d ? [NSJSONSerialization JSONObjectWithData:d options:0 error:nil] : nil;
    return [o isKindOfClass:[NSDictionary class]] ? o : @{};
}

// One side of the ball being drilled (0 the grip, 1 the other side), redrawn after each drag on it.
@interface BFDrillPic : UIImageView
@property (nonatomic) int side;
@property (nonatomic) CGFloat points;
@property (nonatomic, copy) void (^changed)(void);
@property (nonatomic, copy) void (^dragEnded)(void);   // (the pin's line updated once a drag ends)
- (void)redraw;
@end
@implementation BFDrillPic {
    std::vector<uint8_t> _px;
}
- (instancetype)initWithSide:(int)side points:(CGFloat)pts {
    if ((self = [super initWithFrame:CGRectMake(0, 0, pts, pts)])) {
        _side = side;
        _points = pts;
        self.userInteractionEnabled = YES;
        self.contentMode = UIViewContentModeScaleAspectFit;
        self.translatesAutoresizingMaskIntoConstraints = NO;
        [self.widthAnchor constraintEqualToConstant:pts].active = YES;
        [self.heightAnchor constraintEqualToConstant:pts].active = YES;
        [self addGestureRecognizer:[[UIPanGestureRecognizer alloc] initWithTarget:self action:@selector(pan:)]];
    }
    return self;
}
- (int)pixels { return (int)MIN(360, lround(self.points * UIScreen.mainScreen.scale)); }
- (void)pan:(UIPanGestureRecognizer *)g {
    CGPoint t = [g translationInView:self];
    [g setTranslation:CGPointZero inView:self];
    int n = [self pixels];
    float k = n / (float)self.points;
    BFBallDrillDrag(self.side, (float)t.x * k, (float)t.y * k, BFBallDrillRadius(n, n));
    if (self.changed) self.changed();
    if ((g.state == UIGestureRecognizerStateEnded || g.state == UIGestureRecognizerStateCancelled) && self.dragEnded) self.dragEnded();
}
- (void)redraw {
    int n = [self pixels];
    _px.assign((size_t)n * n * 4, 0);
    if (!BFBallDrillRender(self.side, _px.data(), n, n)) return;
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGContextRef ctx = CGBitmapContextCreate(_px.data(), n, n, 8, n * 4, cs, kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
    CGImageRef cg = ctx ? CGBitmapContextCreateImage(ctx) : NULL;
    if (cg) self.image = [UIImage imageWithCGImage:cg scale:UIScreen.mainScreen.scale orientation:UIImageOrientationUp];
    if (cg) CGImageRelease(cg);
    if (ctx) CGContextRelease(ctx);
    CGColorSpaceRelease(cs);
}
@end

// A small section title on our panels (the Ball mods screen's Drilling / Surface and RG).
static UILabel *OSectionTitle(NSString *t) {
    UILabel *l = OLabel(t.uppercaseString, 11, UIFontWeightBold, ODim(0.55));
    return l;
}

// For the menu (Menu.mm): the Ball mods screen for a library ball (2.0.1: drilling, surface and RG / differential in
// one place). Drag either picture to move the design under the holes, twist it round the pin, pick pin down or pin
// up; its surface; its RG; Save keeps it (done gets a line for the menu); Delete takes it out of your library.
void BFShowDrill(int ballId, void (^done)(NSString *message)) {
    NSDictionary *st = ODict(BFBallDrillOpen(ballId));
    if (![st[@"ok"] boolValue]) {
        if (done) done([NSString stringWithFormat:@"Couldn't open the drill: %@.", st[@"error"] ?: @"?"]);
        return;
    }
    UIView *overlay, *card;
    UIStackView *stack = OSheetLook(&overlay, &card, NO, YES);
    if (!overlay) return;
    OMenuHeader(stack, [NSString stringWithFormat:@"Ball mods: %@", st[@"name"] ?: @""], nil);
    __weak UIView *weakOverlay = overlay;
    [stack addArrangedSubview:OSectionTitle(@"Drilling")];
    UILabel *how = OLabel(@"Drag the ball to move its design under the finger holes. The red dot is the pin: move it (Move: Pin) onto the ball's own pin, or put it where you'd drill it.", 12, UIFontWeightRegular, ODim(0.6));
    how.textAlignment = NSTextAlignmentCenter;
    [stack addArrangedSubview:how];
    // the grip's side big, the other side small under it (side by side they don't fit a narrow phone)
    BFDrillPic *grip = [[BFDrillPic alloc] initWithSide:0 points:200];
    BFDrillPic *other = [[BFDrillPic alloc] initWithSide:1 points:84];
    UILabel *otherLabel = OLabel(@"The other side\n(drag it too)", 11, UIFontWeightRegular, ODim(0.6));
    otherLabel.numberOfLines = 2;
    UIStackView *otherRow = [[UIStackView alloc] initWithArrangedSubviews:@[ other, otherLabel ]];
    otherRow.axis = UILayoutConstraintAxisHorizontal;
    otherRow.spacing = 10;
    otherRow.alignment = UIStackViewAlignmentCenter;
    UIStackView *picsCol = [[UIStackView alloc] initWithArrangedSubviews:@[ grip, otherRow ]];
    picsCol.axis = UILayoutConstraintAxisVertical;
    picsCol.spacing = 6;
    picsCol.alignment = UIStackViewAlignmentCenter;
    [stack addArrangedSubview:picsCol];
    __weak BFDrillPic *wg = grip, *wo = other;
    void (^redraw)(void) = ^{ [wg redraw]; [wo redraw]; };
    grip.changed = redraw;
    other.changed = redraw;

    // what a drag moves: the design under the grip, or the pin
    UIButton *moveBall = OMenuButton(@"Move: Ball", ![st[@"movePin"] boolValue]), *movePin = OMenuButton(@"Move: Pin", [st[@"movePin"] boolValue]);
    UIStackView *moves = [[UIStackView alloc] initWithArrangedSubviews:@[ moveBall, movePin ]];
    moves.spacing = 8;
    moves.distribution = UIStackViewDistributionFillEqually;
    [stack addArrangedSubview:moves];
    UIButton *twL = OMenuButton(@"↺ Twist", NO), *twR = OMenuButton(@"Twist ↻", NO);
    [twL addAction:[UIAction actionWithHandler:^(UIAction *a) { BFBallDrillTwist(-15); redraw(); }] forControlEvents:UIControlEventTouchUpInside];
    [twR addAction:[UIAction actionWithHandler:^(UIAction *a) { BFBallDrillTwist(15); redraw(); }] forControlEvents:UIControlEventTouchUpInside];
    UIStackView *twists = [[UIStackView alloc] initWithArrangedSubviews:@[ twL, twR ]];
    twists.spacing = 8;
    twists.distribution = UIStackViewDistributionFillEqually;
    [stack addArrangedSubview:twists];

    BOOL up = [st[@"layout"] isEqual:@"up"];
    UIButton *pinDown = OMenuButton(@"Pin down", !up), *pinUp = OMenuButton(@"Pin up", up);
    UIStackView *layouts = [[UIStackView alloc] initWithArrangedSubviews:@[ pinDown, pinUp ]];
    layouts.spacing = 8;
    layouts.distribution = UIStackViewDistributionFillEqually;
    [stack addArrangedSubview:layouts];
    BOOL nt0 = [st[@"noThumb"] boolValue];
    UIButton *thumb = OMenuButton(nt0 ? @"No thumb hole (two-handed) \u2713" : @"No thumb hole (two-handed)", nt0);
    [stack addArrangedSubview:thumb];
    UIButton *reset = OMenuCancel(@"Start over (logo above the fingers)");
    [stack addArrangedSubview:reset];
    // the surface (2.0.1's grit): the box finish, a grit, or polished; and the RG / differential
    [stack addArrangedSubview:OSectionTitle(@"Surface and core")];
    UIButton *surface = OMenuButton([NSString stringWithFormat:@"Surface: %@ \u25BE", st[@"surfaceName"] ?: @"Box finish"], NO);
    [stack addArrangedSubview:surface];
    UIButton *rg = OMenuButton(@"RG / differential\u2026", NO);
    [rg addAction:[UIAction actionWithHandler:^(UIAction *a) { BFMenuOpenRelease([NSString stringWithFormat:@"rg %d", ballId].UTF8String); }]
        forControlEvents:UIControlEventTouchUpInside];
    [stack addArrangedSubview:rg];
    UILabel *line = OLabel([st[@"surfaceLine"] length] ? [NSString stringWithFormat:@"%@\n%@", st[@"line"] ?: @"", st[@"surfaceLine"]] : st[@"line"] ?: @"", 12, UIFontWeightRegular, ODim(0.7));
    line.textAlignment = NSTextAlignmentCenter;
    [stack addArrangedSubview:line];
    __weak UIButton *wd = pinDown, *wu = pinUp, *wmb = moveBall, *wmp = movePin, *wt = thumb, *ws = surface;
    __weak UILabel *wl = line;
    void (^show)(NSDictionary *) = ^(NSDictionary *s) {
        BOOL u = [s[@"layout"] isEqual:@"up"], mp = [s[@"movePin"] boolValue], nt = [s[@"noThumb"] boolValue];
        OMenuSetFilled(wd, !u);
        OMenuSetFilled(wu, u);
        OMenuSetFilled(wmb, !mp);
        OMenuSetFilled(wmp, mp);
        OMenuSetFilled(wt, nt);
        [wt setTitle:nt ? @"No thumb hole (two-handed) \u2713" : @"No thumb hole (two-handed)" forState:UIControlStateNormal];
        if (s[@"surfaceName"]) [ws setTitle:[NSString stringWithFormat:@"Surface: %@ \u25BE", s[@"surfaceName"]] forState:UIControlStateNormal];
        if (s[@"line"]) wl.text = [s[@"surfaceLine"] length] ? [NSString stringWithFormat:@"%@\n%@", s[@"line"], s[@"surfaceLine"]] : s[@"line"];
        redraw();
    };
    grip.dragEnded = ^{ show(ODict(BFBallDrillState())); };
    other.dragEnded = ^{ show(ODict(BFBallDrillState())); };
    [moveBall addAction:[UIAction actionWithHandler:^(UIAction *a) { show(ODict(BFBallDrillMovePin(false))); }] forControlEvents:UIControlEventTouchUpInside];
    [movePin addAction:[UIAction actionWithHandler:^(UIAction *a) { show(ODict(BFBallDrillMovePin(true))); }] forControlEvents:UIControlEventTouchUpInside];
    [thumb addAction:[UIAction actionWithHandler:^(UIAction *a) { show(ODict(BFBallDrillThumb(![ODict(BFBallDrillState())[@"noThumb"] boolValue]))); }]
        forControlEvents:UIControlEventTouchUpInside];
    [surface addAction:[UIAction actionWithHandler:^(UIAction *a) {
        NSDictionary *now = ODict(BFBallDrillState());
        NSArray *opts = [now[@"surfaces"] isKindOfClass:[NSArray class]] ? now[@"surfaces"] : @[];
        NSMutableArray *names = [NSMutableArray array];
        NSInteger cur = -1;
        for (NSDictionary *o in opts) {
            if ([o[@"v"] integerValue] == [now[@"surface"] integerValue]) cur = (NSInteger)names.count;
            [names addObject:o[@"name"] ?: @""];
        }
        BFShowChoices(@"Surface", @"Rougher (lower grit) grips the oil sooner: earlier, smoother hook, less length, duller. Smoother (higher grit, polish) skids further and turns harder late, and shines.",
                      names, cur, ^(NSInteger i) {
            if (i >= 0 && i < (NSInteger)opts.count) show(ODict(BFBallDrillSurface([opts[i][@"v"] intValue])));
        });
    }] forControlEvents:UIControlEventTouchUpInside];
    [pinDown addAction:[UIAction actionWithHandler:^(UIAction *a) { show(ODict(BFBallDrillLayout(0))); }] forControlEvents:UIControlEventTouchUpInside];
    [pinUp addAction:[UIAction actionWithHandler:^(UIAction *a) { show(ODict(BFBallDrillLayout(1))); }] forControlEvents:UIControlEventTouchUpInside];

    [reset addAction:[UIAction actionWithHandler:^(UIAction *a) { show(ODict(BFBallDrillReset())); }] forControlEvents:UIControlEventTouchUpInside];
    UIButton *save = OMenuButton(@"Save", YES);
    [save addAction:[UIAction actionWithHandler:^(UIAction *a) {
        NSDictionary *r = ODict(BFBallDrillSave());
        ODismiss(weakOverlay);
        if (done) done([r[@"ok"] boolValue] ? [NSString stringWithFormat:@"Drilled: %@.", r[@"line"] ?: @""]
                                            : [NSString stringWithFormat:@"Couldn't save the drill: %@.", r[@"error"] ?: @"?"]);
    }] forControlEvents:UIControlEventTouchUpInside];
    [stack addArrangedSubview:save];
    UIButton *cancel = OMenuCancel(@"Cancel");
    [cancel addAction:[UIAction actionWithHandler:^(UIAction *a) { BFBallDrillClose(); ODismiss(weakOverlay); }] forControlEvents:UIControlEventTouchUpInside];
    [stack addArrangedSubview:cancel];
    // out of your library for good (it used to be each row's Remove, with no question)
    UIButton *del = OMenuCancel(@"Delete from your library\u2026");
    [del setTitleColor:[UIColor colorWithRed:1 green:0.45 blue:0.45 alpha:1] forState:UIControlStateNormal];
    NSString *ballName = st[@"name"] ?: @"this ball";
    [del addAction:[UIAction actionWithHandler:^(UIAction *a) {
        BFConfirm([NSString stringWithFormat:@"Delete %@?", ballName], @"It leaves your library. You can import it again later.", @"Delete", ^{
            BFBallDrillClose();
            BFBallRemove(ballId);
            ODismiss(weakOverlay);
            if (done) done([NSString stringWithFormat:@"Deleted %@.", ballName]);
        });
    }] forControlEvents:UIControlEventTouchUpInside];
    [stack addArrangedSubview:del];
    OPresent(overlay, card, NO);
    redraw();
}

// A list's text reduced for the filter box: lower case, letters and digits only, "!q" as "iq" (Storm's !Q balls).
static NSString *OFilterKey(NSString *t) {
    NSString *l = [[t lowercaseString] stringByReplacingOccurrencesOfString:@"!q" withString:@"iq"];
    NSMutableString *o = [NSMutableString string];
    for (NSUInteger i = 0; i < l.length; i++) {
        unichar c = [l characterAtIndex:i];
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) [o appendFormat:@"%C", c];
    }
    return o;
}

// For the menu (Menu.mm): a long list to pick from on our own panel (the top of the screen, so the keyboard
// doesn't cover it), with a box that narrows it as you type.
void BFShowFilterList(NSString *title, NSString *subtitle, NSArray<NSString *> *titles, NSString *filter, void (^picked)(NSInteger index)) {
    UIView *overlay, *card;
    UIStackView *stack = OSheetLook(&overlay, &card, YES, YES);
    if (!overlay) return;
    OMenuHeader(stack, title, subtitle);
    __weak UIView *weakOverlay = overlay;
    UITextField *f = OMenuField(@"Type to narrow the list", filter);
    f.returnKeyType = UIReturnKeyDone;
    [stack addArrangedSubview:f];
    UILabel *none = OLabel(@"No ball by that name in the list. You can still paste its page's link in the menu.", 12, UIFontWeightRegular, ODim(0.6));
    none.hidden = YES;
    [stack addArrangedSubview:none];
    NSMutableArray<UIButton *> *buttons = [NSMutableArray array];
    NSMutableArray<NSString *> *keys = [NSMutableArray array];
    for (NSInteger i = 0; i < (NSInteger)titles.count; i++) {
        UIButton *b = OMenuButton(titles[i], NO);
        [b addAction:[UIAction actionWithHandler:^(UIAction *a) { ODismiss(weakOverlay); if (picked) picked(i); }] forControlEvents:UIControlEventTouchUpInside];
        [stack addArrangedSubview:b];
        [buttons addObject:b];
        [keys addObject:OFilterKey(titles[i])];
    }
    __weak UITextField *wf = f;
    void (^narrow)(void) = ^{
        NSString *k = OFilterKey(wf.text ?: @"");
        NSInteger shown = 0;
        for (NSUInteger i = 0; i < buttons.count; i++) {
            BOOL on = !k.length || [keys[i] containsString:k];
            buttons[i].hidden = !on;
            shown += on;
        }
        none.hidden = shown > 0;
    };
    [f addAction:[UIAction actionWithHandler:^(UIAction *a) { narrow(); }] forControlEvents:UIControlEventEditingChanged];
    [f addAction:[UIAction actionWithHandler:^(UIAction *a) { [wf resignFirstResponder]; }] forControlEvents:UIControlEventEditingDidEndOnExit];
    narrow();
    UIButton *cancel = OMenuCancel(@"Cancel");
    [cancel addAction:[UIAction actionWithHandler:^(UIAction *a) { ODismiss(weakOverlay); }] forControlEvents:UIControlEventTouchUpInside];
    [stack addArrangedSubview:cancel];
    OPresent(overlay, card, YES);
}

// For the menu (Menu.mm): a few things to type on our own panel in the menu's look, at the top of the screen (the
// keyboard below it); the main button hands back what's in the boxes, Cancel nothing.
static void OAskFields(NSString *title, NSString *subtitle, NSArray<NSString *> *labels, NSArray<NSString *> *values, NSArray<NSString *> *placeholders,
                       UIKeyboardType keyboard, NSString *actionTitle, void (^done)(NSArray<NSString *> *values)) {
    UIView *overlay, *card;
    UIStackView *stack = OSheetLook(&overlay, &card, YES, YES);
    if (!overlay) return;
    OMenuHeader(stack, title, subtitle);
    __weak UIView *weakOverlay = overlay;
    NSMutableArray<UITextField *> *fields = [NSMutableArray array];
    for (NSUInteger i = 0; i < labels.count; i++) {
        if (labels[i].length) [stack addArrangedSubview:OLabel(labels[i], 13, UIFontWeightSemibold, ODim(0.8))];
        UITextField *f = OMenuField(i < placeholders.count ? placeholders[i] : @"", i < values.count ? values[i] : @"");
        f.font = OFont(17, UIFontWeightRegular);
        f.keyboardType = keyboard;
        [stack addArrangedSubview:f];
        [fields addObject:f];
    }
    UIButton *save = OMenuButton(actionTitle, YES);
    [save addAction:[UIAction actionWithHandler:^(UIAction *a) {
        NSMutableArray<NSString *> *out = [NSMutableArray array];
        for (UITextField *f in fields) [out addObject:[f.text stringByReplacingOccurrencesOfString:@"," withString:@"."] ?: @""];
        ODismiss(weakOverlay);
        if (done) done(out);
    }] forControlEvents:UIControlEventTouchUpInside];
    UIButton *cancel = OMenuCancel(@"Cancel");
    [cancel addAction:[UIAction actionWithHandler:^(UIAction *a) { ODismiss(weakOverlay); }] forControlEvents:UIControlEventTouchUpInside];
    [stack addArrangedSubview:save];
    [stack addArrangedSubview:cancel];
    OPresent(overlay, card, YES);
    if (fields.count) [fields[0] becomeFirstResponder];
}

// For the menu (Menu.mm): a few numbers to type (decimal keypad); Save hands back what's in the boxes, Cancel nothing.
void BFAskNumbers(NSString *title, NSString *subtitle, NSArray<NSString *> *labels, NSArray<NSString *> *values, void (^done)(NSArray<NSString *> *values)) {
    OAskFields(title, subtitle, labels, values, @[], UIKeyboardTypeDecimalPad, @"Save", done);
}

// For the menu (Menu.mm): one line to type (numbers and punctuation keyboard); the action button hands it back.
void BFAskText(NSString *title, NSString *subtitle, NSString *placeholder, NSString *value, NSString *actionTitle, void (^done)(NSString *text)) {
    OAskFields(title, subtitle, @[ @"" ], value ? @[ value ] : @[], @[ placeholder ?: @"" ], UIKeyboardTypeNumbersAndPunctuation, actionTitle,
               ^(NSArray<NSString *> *v) { if (done) done(v.firstObject ?: @""); });
}

// Show a system screen (share sheet, photo picker) from a small window of our own, so it doesn't
// depend on the game's own view controllers.
static UIWindow *sPresenterWindow;
static void OPresentVC(UIViewController *vc) {
    UIWindow *game = OHostWindow();
    if (!sPresenterWindow && game.windowScene) {
        sPresenterWindow = [[UIWindow alloc] initWithWindowScene:game.windowScene];
        sPresenterWindow.windowLevel = UIWindowLevelAlert + 1;
        sPresenterWindow.backgroundColor = UIColor.clearColor;
        sPresenterWindow.rootViewController = [UIViewController new];
        sPresenterWindow.rootViewController.view.backgroundColor = UIColor.clearColor;
    }
    UIViewController *root = sPresenterWindow.rootViewController;
    if (!root) { [OTopController() presentViewController:vc animated:YES completion:nil]; return; }
    sPresenterWindow.hidden = NO;
    [root presentViewController:vc animated:YES completion:nil];
}
static void ODonePresenting(void) {             // hide our window and give the game its window back
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(0.4 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
        if (sPresenterWindow.rootViewController.presentedViewController) return;
        sPresenterWindow.hidden = YES;
        for (UIScene *scene in [UIApplication sharedApplication].connectedScenes)
            if ([scene isKindOfClass:[UIWindowScene class]])
                for (UIWindow *w in ((UIWindowScene *)scene).windows)
                    if (w != sPresenterWindow && !w.hidden) { [w makeKeyWindow]; return; }
    });
}

#pragma mark - storage

// Your patterns live in NSUserDefaults (as up to 1.7.6) and, since 1.7.7, also in oil_patterns.json in BowlingPlus's
// own folder, which is used if the NSUserDefaults copy is gone (the game clearing its PlayerPrefs clears that store).
// The same goes for the pin library (pin_library.json). MirroredArray gives the list and writes the file copy once.
static NSArray *MirroredArray(NSString *key, NSString *oldKey, NSString *file) {
    NSUserDefaults *ud = [NSUserDefaults standardUserDefaults];
    NSArray *a = [ud arrayForKey:key] ?: (oldKey ? [ud arrayForKey:oldKey] : nil);
    static NSMutableSet *mirrored;
    if (!mirrored) mirrored = [NSMutableSet set];
    if (a && ![mirrored containsObject:file]) {
        [mirrored addObject:file];
        if (!BFReadJsonFile(file)) BFWriteJsonFile(file, a);    // first run of 1.7.7: the file copy starts now
    }
    if (!a) {
        id f = BFReadJsonFile(file);
        if ([f isKindOfClass:[NSArray class]] && [f count]) {
            a = f;
            [ud setObject:a forKey:key];                     // and the NSUserDefaults copy is back
            BFLog(@"%@: NSUserDefaults had none, so they came back from %@ (%lu)", key, file, (unsigned long)a.count);
        }
    }
    return a;
}

static NSMutableArray<NSDictionary *> *LoadPatterns(void) {
    NSMutableArray *out = [NSMutableArray array];
    for (id p in MirroredArray(kPatternsKey, @"BowlingFix.oilPatterns", @"oil_patterns.json"))   // or saved before the rename
        if ([p isKindOfClass:[NSDictionary class]] && [p[@"id"] isKindOfClass:[NSString class]]) [out addObject:p];
    return out;
}
static void SavePatterns(NSArray *patterns) {
    [[NSUserDefaults standardUserDefaults] setObject:patterns forKey:kPatternsKey];
    BFWriteJsonFile(@"oil_patterns.json", patterns);
}
static NSString *ActiveId(void) {
    NSUserDefaults *ud = [NSUserDefaults standardUserDefaults];
    if ([ud objectForKey:kActiveKey]) return [ud stringForKey:kActiveKey];
    return [ud stringForKey:@"BowlingFix.oilActive"];                 // saved before the rename
}
static NSDictionary *PatternById(NSString *pid) {
    if (!pid.length) return nil;
    for (NSDictionary *p in BFOilCollection()) if ([p[@"id"] isEqualToString:pid]) return p;
    for (NSDictionary *p in LoadPatterns()) if ([p[@"id"] isEqualToString:pid]) return p;
    return nil;
}
static void ApplyActive(void) { Json p = JsonOfNS(PatternById(ActiveId())); BFOilSetCustom(&p); }
static void SetActiveId(NSString *pid) {
    [[NSUserDefaults standardUserDefaults] setObject:pid ?: @"" forKey:kActiveKey];   // "" = off (so the old name isn't used)
    ApplyActive();
}
static void UpsertPattern(NSDictionary *p) {
    NSMutableArray *all = LoadPatterns();
    NSUInteger i = [all indexOfObjectPassingTest:^BOOL(NSDictionary *x, NSUInteger idx, BOOL *stop) { return [x[@"id"] isEqualToString:p[@"id"]]; }];
    if (i == NSNotFound) [all addObject:p]; else all[i] = p;
    SavePatterns(all);
    if ([p[@"id"] isEqualToString:ActiveId()]) ApplyActive();
}

#pragma mark - steps, sharing codes

static int Clampi(id v, int lo, int hi, int def) {
    if (![v respondsToSelector:@selector(intValue)]) return def;
    int x = [v intValue];
    return x < lo ? lo : x > hi ? hi : x;
}

// [[start, stop, loads, speed, travelToFeet], ...]. Boards are 1-39 from the left (38 = 2R), like the
// game's Kegel files. The engine works out each step's end from loads x speed; travelToFeet only
// matters for zero-load (travel-only) steps, exactly like a real Kegel machine.
static NSArray *CleanSteps(id raw) {
    NSMutableArray *out = [NSMutableArray array];
    if (![raw isKindOfClass:[NSArray class]]) return out;
    for (id s in raw) {
        if (![s isKindOfClass:[NSArray class]] || [s count] < 4 || out.count >= 40) continue;
        int a = Clampi(s[0], 1, 39, 2), b = Clampi(s[1], 1, 39, 38);
        float ft = [s count] > 4 && [s[4] respondsToSelector:@selector(floatValue)] ? [s[4] floatValue] : 0;
        ft = roundf(fminf(fmaxf(ft, 0), 70) * 100) / 100;     // keep Kegel files' exact distances (3.92 ft)
        int ul = [s count] > 5 ? Clampi(s[5], 5, 150, 50) : 50;            // microliters per board (the sheet's MICS)
        [out addObject:@[ @(MIN(a, b)), @(MAX(a, b)), @(Clampi(s[2], 0, 99, 2)), @(Clampi(s[3], 6, 30, 14)), @(ft), @(ul) ]];
    }
    return out;
}

static NSString *BoardLabel(int b) {          // Kegel boards 1-39: 2 = "2L", 38 = "2R"
    if (b < 20) return [NSString stringWithFormat:@"%dL", b];
    if (b == 20) return @"20";
    return [NSString stringWithFormat:@"%dR", 40 - b];
}

static NSString *EncodePattern(NSDictionary *p) {
    NSDictionary *j = @{ @"v": @1, @"n": p[@"name"] ?: @"Custom", @"b": p[@"base"] ?: @0,
                         @"f": CleanSteps(p[@"fwd"]), @"r": CleanSteps(p[@"rev"]), @"d": @(Clampi(p[@"drop"], 0, 60, 0)), @"x": @([p[@"exact"] boolValue]),
                         @"p": @([p[@"precise"] boolValue]), @"t": @(Clampi(p[@"feet"], 0, 60, 0)) };
    NSData *json = [NSJSONSerialization dataWithJSONObject:j options:0 error:nil];
    NSData *z = [json compressedDataUsingAlgorithm:NSDataCompressionAlgorithmZlib error:nil] ?: json;
    NSString *b = [z base64EncodedStringWithOptions:0];
    b = [[[b stringByReplacingOccurrencesOfString:@"+" withString:@"-"] stringByReplacingOccurrencesOfString:@"/" withString:@"_"]
         stringByReplacingOccurrencesOfString:@"=" withString:@""];
    return [kCodePrefix stringByAppendingString:b];
}

static NSDictionary *DecodePattern(NSString *code) {
    NSRange r = [code rangeOfString:kCodePrefix];
    if (!code || r.location == NSNotFound) return nil;
    NSString *b = [[[code substringFromIndex:NSMaxRange(r)] componentsSeparatedByCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet] firstObject];
    b = [[b stringByReplacingOccurrencesOfString:@"-" withString:@"+"] stringByReplacingOccurrencesOfString:@"_" withString:@"/"];
    while (b.length % 4) b = [b stringByAppendingString:@"="];
    NSData *z = [[NSData alloc] initWithBase64EncodedString:b options:0];
    if (!z) return nil;
    NSData *json = [z decompressedDataUsingAlgorithm:NSDataCompressionAlgorithmZlib error:nil] ?: z;
    NSDictionary *j = [NSJSONSerialization JSONObjectWithData:json options:0 error:nil];
    if (![j isKindOfClass:[NSDictionary class]]) return nil;
    NSArray *f = CleanSteps(j[@"f"]), *rv = CleanSteps(j[@"r"]);
    if (!f.count && !rv.count) return nil;
    NSString *name = [j[@"n"] isKindOfClass:[NSString class]] ? [j[@"n"] substringToIndex:MIN((NSUInteger)40, [j[@"n"] length])] : @"Imported";
    return @{ @"id": NSUUID.UUID.UUIDString, @"name": name, @"base": @(Clampi(j[@"b"], 0, 999, 0)), @"fwd": f, @"rev": rv,
              @"drop": @(Clampi(j[@"d"], 0, 60, 0)), @"exact": @([j[@"x"] boolValue]),
              @"precise": @([j[@"p"] boolValue]), @"feet": @(Clampi(j[@"t"], 0, 60, 0)) };
}

#pragma mark - oil preview (thickness colors, like a Kegel sheet)

// The game's own oil colors barely change once oil is thicker than a few units, so every pattern looks
// flat. Previews use a thickness ramp instead: light cyan = thin, through blue, to navy = thick.
// The scale is fixed (the game's oil units, 0-75), so patterns compare fairly.
static const float kThickMax = 75;
static void ThicknessRGB(float v, CGFloat out[3]) {
    static const CGFloat stops[5][4] = {
        { 0.00, 0.80, 0.97, 1.00 }, { 0.25, 0.35, 0.85, 0.95 }, { 0.50, 0.20, 0.55, 0.90 },
        { 0.75, 0.12, 0.25, 0.70 }, { 1.00, 0.07, 0.10, 0.40 } };
    CGFloat t = fmin(fmax(v / kThickMax, 0), 1);
    for (int i = 1; i < 5; i++) {
        if (t <= stops[i][0]) {
            CGFloat f = (t - stops[i - 1][0]) / (stops[i][0] - stops[i - 1][0]);
            for (int k = 0; k < 3; k++) out[k] = stops[i - 1][k + 1] + (stops[i][k + 1] - stops[i - 1][k + 1]) * f;
            return;
        }
    }
    for (int k = 0; k < 3; k++) out[k] = stops[4][k + 1];
}

static UIView *OLegend(void) {                 // [Thin ====gradient==== Thick]
    CGSize sz = CGSizeMake(160, 10);
    UIImage *bar = [[[UIGraphicsImageRenderer alloc] initWithSize:sz] imageWithActions:^(UIGraphicsImageRendererContext *ctx) {
        for (int x = 0; x < (int)sz.width; x++) {
            CGFloat c[3];
            ThicknessRGB((x + 1) / sz.width * kThickMax, c);
            [[UIColor colorWithRed:c[0] green:c[1] blue:c[2] alpha:1] setFill];
            UIRectFill(CGRectMake(x, 0, 1, sz.height));
        }
    }];
    UIImageView *iv = [[UIImageView alloc] initWithImage:bar];
    iv.layer.cornerRadius = 4;
    iv.clipsToBounds = YES;
    [iv.widthAnchor constraintEqualToConstant:sz.width].active = YES;
    [iv.heightAnchor constraintEqualToConstant:sz.height].active = YES;
    UIStackView *row = OStack(@[OLabel(@"Thin oil", 11, UIFontWeightSemibold, ODim(0.5)), iv,
                                OLabel(@"Thick oil", 11, UIFontWeightSemibold, ODim(0.5))], UILayoutConstraintAxisHorizontal, 8);
    UIView *wrap = [UIView new];
    row.translatesAutoresizingMaskIntoConstraints = NO;
    [wrap addSubview:row];
    [NSLayoutConstraint activateConstraints:@[
        [row.topAnchor constraintEqualToAnchor:wrap.topAnchor], [row.bottomAnchor constraintEqualToAnchor:wrap.bottomAnchor],
        [row.centerXAnchor constraintEqualToAnchor:wrap.centerXAnchor],
    ]];
    return wrap;
}

// Lane drawn sideways: foul line on the left, pins on the right, the bowler's left boards on top.
static UIImage *RenderPreview(NSDictionary *r, CGSize size) {
    int w = [r[@"w"] intValue], h = [r[@"h"] intValue];
    NSData *grid = r[@"grid"];
    if (w <= 0 || h <= 0 || grid.length < sizeof(float) * w * h) return nil;
    const float *g = (const float *)grid.bytes;
    int cols = MIN(h, 480), rows = w;
    NSMutableData *px = [NSMutableData dataWithLength:(size_t)cols * rows * 4];
    uint8_t *p = (uint8_t *)px.mutableBytes;
    for (int y = 0; y < rows; y++) {
        for (int x = 0; x < cols; x++) {
            int hy = (int)((long)x * h / cols);
            float v = g[(size_t)y * h + hy];
            CGFloat wr = 0.86, wg = 0.70, wb = 0.50, c[3];               // lane wood
            ThicknessRGB(v, c);
            CGFloat a = v > 0.01 ? 0.9 : 0;
            uint8_t *o = p + ((size_t)(rows - 1 - y) * cols + x) * 4;   // top edge = the bowler's left
            o[0] = (uint8_t)(255 * (wr * (1 - a) + c[0] * a));
            o[1] = (uint8_t)(255 * (wg * (1 - a) + c[1] * a));
            o[2] = (uint8_t)(255 * (wb * (1 - a) + c[2] * a));
            o[3] = 255;
        }
    }
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGDataProviderRef dp = CGDataProviderCreateWithCFData((__bridge CFDataRef)px);
    CGImageRef img = CGImageCreate(cols, rows, 8, 32, cols * 4, cs, kCGBitmapByteOrderDefault | kCGImageAlphaNoneSkipLast, dp, NULL, false, kCGRenderingIntentDefault);
    UIGraphicsImageRenderer *ren = [[UIGraphicsImageRenderer alloc] initWithSize:size];
    UIImage *out = [ren imageWithActions:^(UIGraphicsImageRendererContext *ctx) {
        CGContextRef c = ctx.CGContext;
        CGContextSetInterpolationQuality(c, kCGInterpolationHigh);
        CGContextSaveGState(c);
        CGContextTranslateCTM(c, 0, size.height);
        CGContextScaleCTM(c, 1, -1);
        CGContextDrawImage(c, CGRectMake(0, 0, size.width, size.height), img);
        CGContextRestoreGState(c);
        [[UIColor colorWithWhite:0 alpha:0.18] setFill];               // arrows ~15 ft, foul line
        CGFloat ft = size.width / 60.0;
        UIRectFill(CGRectMake(15 * ft, 0, 1, size.height));
        UIRectFill(CGRectMake(0, 0, 2, size.height));
    }];
    CGImageRelease(img);
    CGDataProviderRelease(dp);
    CGColorSpaceRelease(cs);
    return out;
}

#pragma mark - a big, thumb-friendly stepper

@interface BFOilStepper : UIView
@property (nonatomic, copy) NSString *(^format)(int value);
@property (nonatomic, copy) void (^changed)(int value);
@property (nonatomic) int value, minValue, maxValue;
@property (nonatomic, strong) UILabel *valueLabel;
- (instancetype)initWithTitle:(NSString *)title min:(int)lo max:(int)hi;
@end

@implementation BFOilStepper
- (instancetype)initWithTitle:(NSString *)title min:(int)lo max:(int)hi {
    if ((self = [super init])) {
        _minValue = lo;
        _maxValue = hi;
        self.backgroundColor = ODim(0.07);
        self.layer.cornerRadius = 10;
        UILabel *t = OLabel(title, 10, UIFontWeightBold, ODim(0.5));
        t.textAlignment = NSTextAlignmentCenter;
        _valueLabel = OLabel(@"", 16, UIFontWeightHeavy, UIColor.whiteColor);
        _valueLabel.textAlignment = NSTextAlignmentCenter;
        UIButton *minus = [UIButton buttonWithType:UIButtonTypeSystem], *plus = [UIButton buttonWithType:UIButtonTypeSystem];
        [minus setTitle:@"\u2212" forState:UIControlStateNormal];
        [plus setTitle:@"+" forState:UIControlStateNormal];
        for (UIButton *b in @[minus, plus]) {
            b.titleLabel.font = OFont(22, UIFontWeightBold);
            [b setTitleColor:OYellow() forState:UIControlStateNormal];
            [b.widthAnchor constraintEqualToConstant:34].active = YES;
            [b.heightAnchor constraintEqualToConstant:40].active = YES;
        }
        minus.tag = -1;
        plus.tag = 1;
        [minus addTarget:self action:@selector(step:) forControlEvents:UIControlEventTouchUpInside];
        [plus addTarget:self action:@selector(step:) forControlEvents:UIControlEventTouchUpInside];
        UIStackView *mid = OStack(@[t, _valueLabel], UILayoutConstraintAxisVertical, 0);
        UIStackView *row = OStack(@[minus, mid, plus], UILayoutConstraintAxisHorizontal, 0);
        row.translatesAutoresizingMaskIntoConstraints = NO;
        [self addSubview:row];
        [NSLayoutConstraint activateConstraints:@[
            [row.topAnchor constraintEqualToAnchor:self.topAnchor constant:2],
            [row.bottomAnchor constraintEqualToAnchor:self.bottomAnchor constant:-2],
            [row.leadingAnchor constraintEqualToAnchor:self.leadingAnchor],
            [row.trailingAnchor constraintEqualToAnchor:self.trailingAnchor],
        ]];
    }
    return self;
}
- (void)setValue:(int)value {
    _value = MAX(_minValue, MIN(_maxValue, value));
    self.valueLabel.text = self.format ? self.format(_value) : [NSString stringWithFormat:@"%d", _value];
}
- (void)step:(UIButton *)b {
    int v = MAX(self.minValue, MIN(self.maxValue, self.value + (int)b.tag));
    if (v == self.value) return;
    self.value = v;
    [[UISelectionFeedbackGenerator new] selectionChanged];
    if (self.changed) self.changed(v);
}
@end

#pragma mark - pattern editor

@interface BFOilEditor : NSObject <UITextFieldDelegate>
@property (nonatomic, strong) NSMutableDictionary *pattern;
@property (nonatomic, strong) NSMutableArray<NSMutableArray<NSNumber *> *> *fwd, *rev;
@property (nonatomic, strong) UIView *overlay, *card;
@property (nonatomic, strong) UIStackView *fwdStack, *revStack;
@property (nonatomic, strong) UITextField *nameField;
@property (nonatomic, strong) UIImageView *preview;
@property (nonatomic, strong) UILabel *stats;
@property (nonatomic, strong) UIButton *baseButton;
@property (nonatomic, strong) BFOilStepper *dropStepper;
@property (nonatomic, strong) NSMutableArray<UILabel *> *fwdEnds, *revEnds;
@property (nonatomic, copy) void (^onDone)(NSDictionary *saved);
+ (void)editPattern:(NSDictionary *)p done:(void (^)(NSDictionary *saved))done;
@end

static BFOilEditor *sEditor;

@implementation BFOilEditor

+ (void)editPattern:(NSDictionary *)p done:(void (^)(NSDictionary *))done {
    BFOilEditor *e = [BFOilEditor new];
    e.onDone = done;
    e.pattern = [p mutableCopy] ?: [NSMutableDictionary dictionary];
    if (!e.pattern[@"id"]) e.pattern[@"id"] = NSUUID.UUID.UUIDString;
    e.fwd = [NSMutableArray array];
    e.rev = [NSMutableArray array];
    for (NSArray *s in CleanSteps(p[@"fwd"])) [e.fwd addObject:[s mutableCopy]];
    for (NSArray *s in CleanSteps(p[@"rev"])) [e.rev addObject:[s mutableCopy]];
    if (!p) [e startFrom:0 announce:NO];        // a new pattern starts as a copy of a real one
    sEditor = e;
    [e build];
}

- (void)startFrom:(int)index announce:(BOOL)announce {
    self.pattern[@"base"] = @(index);
    NSDictionary *r = BFOilReady() ? OilCompute(index, nil, nil, 0, NO, 0, NO) : nil;
    self.pattern[@"exact"] = @(r != nil);              // keep the game's own step distances
    self.pattern[@"precise"] = @(r != nil);            // and use them as they are (the game's file values)
    if ([r[@"feet"] intValue] > 0) self.pattern[@"feet"] = r[@"feet"]; else [self.pattern removeObjectForKey:@"feet"];
    int tdrop = [r[@"tdrop"] intValue];
    if (tdrop > 0) self.pattern[@"drop"] = @(tdrop);   // the start pattern's reverse brush drop
    [self.dropStepper setValue:[self.pattern[@"drop"] intValue]];
    [self.fwd removeAllObjects];
    [self.rev removeAllObjects];
    for (NSArray *s in CleanSteps(r[@"fwd"])) [self.fwd addObject:[s mutableCopy]];
    for (NSArray *s in CleanSteps(r[@"rev"])) [self.rev addObject:[s mutableCopy]];
    if (!self.fwd.count) {                        // game not loaded yet: a simple house-style start
        for (NSArray *s in @[ @[@2, @38, @2, @14, @0], @[@4, @36, @3, @16, @0], @[@7, @33, @4, @18, @0], @[@10, @30, @3, @20, @0], @[@2, @38, @0, @26, @40] ])
            [self.fwd addObject:[s mutableCopy]];
        for (NSArray *s in @[ @[@8, @32, @3, @20, @0], @[@5, @35, @2, @18, @0] ]) [self.rev addObject:[s mutableCopy]];
    }
    if (announce) { [self rebuildSteps]; [self schedulePreview]; }
}

- (void)build {
    UIView *overlay, *card;
    UIStackView *stack = OSheet(&overlay, &card, NO);
    self.overlay = overlay;
    self.card = card;

    UIButton *cancel = OButton(@"Cancel", NO, self, @selector(cancel));
    UIButton *save = OButton(@"Save", YES, self, @selector(save));
    UILabel *title = OLabel(@"Oil pattern", 18, UIFontWeightHeavy, UIColor.whiteColor);
    title.textAlignment = NSTextAlignmentCenter;
    UIStackView *head = OStack(@[cancel, title, save], UILayoutConstraintAxisHorizontal, 8);
    head.distribution = UIStackViewDistributionEqualCentering;
    [stack addArrangedSubview:head];

    UITextField *f = [UITextField new];
    f.text = self.pattern[@"name"] ?: @"My pattern";
    f.font = OFont(17, UIFontWeightBold);
    f.textColor = UIColor.whiteColor;
    f.backgroundColor = ODim(0.08);
    f.layer.cornerRadius = 12;
    f.leftView = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 12, 10)];
    f.leftViewMode = UITextFieldViewModeAlways;
    f.clearButtonMode = UITextFieldViewModeWhileEditing;
    f.returnKeyType = UIReturnKeyDone;
    f.keyboardAppearance = UIKeyboardAppearanceDark;
    f.delegate = self;
    [f.heightAnchor constraintEqualToConstant:44].active = YES;
    self.nameField = f;
    [stack addArrangedSubview:f];

    // machine settings + starting steps from a real pattern
    self.baseButton = OButton(@"", NO, nil, nil);
    self.baseButton.contentHorizontalAlignment = UIControlContentHorizontalAlignmentLeft;
    [self.baseButton addTarget:self action:@selector(pickStart) forControlEvents:UIControlEventTouchUpInside];
    [self refreshBaseMenu];
    [stack addArrangedSubview:self.baseButton];

    // the sheet's "Reverse Brush Drop": the engine only lays reverse oil short of it
    BFOilStepper *drop = [[BFOilStepper alloc] initWithTitle:@"REVERSE BRUSH DROP" min:0 max:60];
    drop.format = ^NSString *(int v) { return v > 0 ? [NSString stringWithFormat:@"%d ft", v] : @"from start pattern"; };
    drop.value = [self.pattern[@"drop"] intValue];
    __weak BFOilEditor *weakSelf = self;
    drop.changed = ^(int v) { weakSelf.pattern[@"drop"] = @(v); [weakSelf schedulePreview]; };
    self.dropStepper = drop;
    [stack addArrangedSubview:drop];

    self.preview = [UIImageView new];
    self.preview.layer.cornerRadius = 10;
    self.preview.clipsToBounds = YES;
    self.preview.backgroundColor = [UIColor colorWithRed:0.86 green:0.70 blue:0.50 alpha:1];
    [self.preview.heightAnchor constraintEqualToConstant:96].active = YES;
    [stack addArrangedSubview:self.preview];
    UIStackView *axis = OStack(@[OLabel(@"Foul line", 10, UIFontWeightSemibold, ODim(0.45)), [UIView new],
                                 OLabel(@"Arrows", 10, UIFontWeightSemibold, ODim(0.45)), [UIView new],
                                 OLabel(@"Pins \u2192", 10, UIFontWeightSemibold, ODim(0.45))], UILayoutConstraintAxisHorizontal, 4);
    axis.distribution = UIStackViewDistributionEqualSpacing;
    [stack addArrangedSubview:axis];
    [stack addArrangedSubview:OLegend()];
    self.stats = OLabel(@"", 13, UIFontWeightSemibold, OYellow());
    [stack addArrangedSubview:self.stats];

    self.fwdStack = OStack(nil, UILayoutConstraintAxisVertical, 8);
    self.revStack = OStack(nil, UILayoutConstraintAxisVertical, 8);
    [stack addArrangedSubview:[self tab:@"Forward oil"]];
    [stack addArrangedSubview:self.fwdStack];
    [stack addArrangedSubview:OButton(@"+ Add forward step", NO, self, @selector(addFwd))];
    [stack addArrangedSubview:[self tab:@"Reverse oil"]];
    [stack addArrangedSubview:self.revStack];
    [stack addArrangedSubview:OButton(@"+ Add reverse step", NO, self, @selector(addRev))];
    [stack addArrangedSubview:OLabel(@"Boards: 2L is the 2nd board from the left, 2R the 2nd from the right. Like a real Kegel machine, each step's distance comes from loads \u00D7 speed (0 loads = travel without oil), and colors show how thick the oil is.",
                                     12, UIFontWeightRegular, ODim(0.5))];
    [self rebuildSteps];
    OPresent(overlay, card, NO);
    [self schedulePreview];
}

- (UIView *)tab:(NSString *)text {               // the game's yellow tab look
    UILabel *l = OLabel(text.uppercaseString, 13, UIFontWeightHeavy, [UIColor colorWithWhite:0.1 alpha:1]);
    l.textAlignment = NSTextAlignmentCenter;
    l.backgroundColor = OYellow();
    l.layer.cornerRadius = 9;
    l.clipsToBounds = YES;
    [l.heightAnchor constraintEqualToConstant:30].active = YES;
    return l;
}

- (void)refreshBaseMenu {
    NSString *from = self.pattern[@"from"];
    if (!from.length) {
        int base = [self.pattern[@"base"] intValue];
        for (NSDictionary *b in (BFOilReady() ? OilBuiltins() : @[])) if ([b[@"index"] intValue] == base) from = b[@"name"];
    }
    [self.baseButton setTitle:[NSString stringWithFormat:@"Start from: %@  \u25BE", from ?: @"a game pattern"] forState:UIControlStateNormal];
}

// our own picker (iOS pop-up menus don't open inside the game)
- (void)pickStart {
    __weak BFOilEditor *weak = self;
    NSMutableArray *items = [NSMutableArray array];
    for (NSDictionary *c in BFOilCollection())
        [items addObject:@{ @"title": [NSString stringWithFormat:@"\u2605 %@ \u00B7 %@ ft", c[@"name"], c[@"feet"]], @"action": ^{ [weak startFromPattern:c]; } }];
    for (NSDictionary *b in (BFOilReady() ? OilBuiltins() : @[])) {
        int idx = [b[@"index"] intValue];
        NSString *name = b[@"name"];
        [items addObject:@{ @"title": [NSString stringWithFormat:@"%@ \u00B7 %@ ft", name, b[@"feet"]], @"action": ^{
            [weak startFrom:idx announce:YES];
            weak.pattern[@"from"] = name;
            [weak refreshBaseMenu];
        } }];
    }
    if (!items.count) { OToast(@"Open a game first so the patterns are loaded"); return; }
    OChoose(@"Start from", @"Replaces your steps with a copy of this pattern's steps, so you can tweak it.", items);
}

- (void)startFromPattern:(NSDictionary *)c {
    self.pattern[@"base"] = c[@"base"] ?: @0;
    self.pattern[@"exact"] = c[@"exact"] ?: @NO;
    self.pattern[@"precise"] = c[@"precise"] ?: @NO;
    if (c[@"feet"]) self.pattern[@"feet"] = c[@"feet"]; else [self.pattern removeObjectForKey:@"feet"];
    self.pattern[@"drop"] = c[@"drop"] ?: @0;
    [self.dropStepper setValue:[c[@"drop"] intValue]];
    self.pattern[@"from"] = c[@"name"];
    [self.fwd removeAllObjects];
    [self.rev removeAllObjects];
    for (NSArray *st in CleanSteps(c[@"fwd"])) [self.fwd addObject:[st mutableCopy]];
    for (NSArray *st in CleanSteps(c[@"rev"])) [self.rev addObject:[st mutableCopy]];
    [self rebuildSteps];
    [self schedulePreview];
    [self refreshBaseMenu];
}

- (void)rebuildSteps {
    self.fwdEnds = [NSMutableArray array];
    self.revEnds = [NSMutableArray array];
    for (UIStackView *s in @[self.fwdStack, self.revStack]) for (UIView *v in s.arrangedSubviews) [v removeFromSuperview];
    for (NSUInteger i = 0; i < self.fwd.count; i++) [self.fwdStack addArrangedSubview:[self stepRow:self.fwd index:i ends:self.fwdEnds]];
    for (NSUInteger i = 0; i < self.rev.count; i++) [self.revStack addArrangedSubview:[self stepRow:self.rev index:i ends:self.revEnds]];
}

- (UIView *)stepRow:(NSMutableArray<NSMutableArray<NSNumber *> *> *)list index:(NSUInteger)i ends:(NSMutableArray *)ends {
    NSMutableArray<NSNumber *> *s = list[i];
    UIView *box = [UIView new];
    box.backgroundColor = ODim(0.04);
    box.layer.cornerRadius = 12;
    UILabel *name = OLabel([NSString stringWithFormat:@"Step %lu", (unsigned long)i + 1], 13, UIFontWeightHeavy, UIColor.whiteColor);
    UILabel *end = OLabel(@"", 12, UIFontWeightSemibold, ODim(0.55));
    [ends addObject:end];
    UIButton *del = [UIButton buttonWithType:UIButtonTypeSystem];
    [del setTitle:@"\u2715" forState:UIControlStateNormal];
    [del setTitleColor:ODim(0.5) forState:UIControlStateNormal];
    del.titleLabel.font = OFont(16, UIFontWeightBold);
    __weak BFOilEditor *weak = self;
    [del addAction:[UIAction actionWithHandler:^(UIAction *a) {
        [list removeObjectAtIndex:i];
        weak.pattern[@"exact"] = @NO;
        weak.pattern[@"precise"] = @NO;
        [weak.pattern removeObjectForKey:@"feet"];
        [weak rebuildSteps];
        [weak schedulePreview];
    }] forControlEvents:UIControlEventTouchUpInside];
    UIStackView *top = OStack(@[name, end, [UIView new], del], UILayoutConstraintAxisHorizontal, 8);

    while (s.count < 5) [s addObject:@0];
    if (s.count < 6) [s addObject:@50];
    NSString *titles[5] = { @"START", @"STOP", @"LOADS", @"SPEED in/s", @"TRAVEL TO (no oil)" };
    int lo[5] = { 1, 1, 0, 6, 0 }, hi[5] = { 39, 39, 99, 30, 70 };
    BFOilStepper *mics = [[BFOilStepper alloc] initWithTitle:@"MICS (\u00B5L)" min:5 max:150];
    mics.format = ^NSString *(int v) { return [NSString stringWithFormat:@"%d", v]; };
    mics.value = s[5].intValue;
    mics.changed = ^(int v) { s[5] = @(v); [weak schedulePreview]; };
    BOOL forward = list == self.fwd;
    NSMutableArray<BFOilStepper *> *steppers = [NSMutableArray array];
    for (int k = 0; k < 5; k++) {
        BFOilStepper *st = [[BFOilStepper alloc] initWithTitle:titles[k] min:lo[k] max:hi[k]];
        if (k < 2) st.format = ^NSString *(int v) { return BoardLabel(v); };
        if (k == 4) st.format = ^NSString *(int v) { return [NSString stringWithFormat:@"%d ft", v]; };
        st.value = k == 4 ? (int)lroundf(s[4].floatValue) : s[k].intValue;
        [steppers addObject:st];
    }
    BFOilStepper *travel = steppers[4];
    travel.hidden = s[2].intValue != 0;
    for (int k = 0; k < 5; k++) {
        steppers[k].changed = ^(int v) {
            s[k] = @(v);
            if (k == 2 || k == 3) { weak.pattern[@"exact"] = @NO; weak.pattern[@"precise"] = @NO; [weak.pattern removeObjectForKey:@"feet"]; }   // distances now come from loads x speed
            if (k == 2) {                              // zero loads = machine travels without oil
                travel.hidden = v != 0;
                if (v == 0 && forward && s[4].floatValue < 1) { s[4] = @(40); travel.value = 40; }
            }
            [weak schedulePreview];
        };
    }
    UIStackView *r1 = OStack(@[steppers[0], steppers[1]], UILayoutConstraintAxisHorizontal, 8);
    UIStackView *r2 = OStack(@[steppers[2], steppers[3]], UILayoutConstraintAxisHorizontal, 8);
    r1.distribution = r2.distribution = UIStackViewDistributionFillEqually;
    UIStackView *col = OStack(@[top, r1, r2, mics, travel], UILayoutConstraintAxisVertical, 8);
    col.translatesAutoresizingMaskIntoConstraints = NO;
    [box addSubview:col];
    [NSLayoutConstraint activateConstraints:@[
        [col.topAnchor constraintEqualToAnchor:box.topAnchor constant:10],
        [col.bottomAnchor constraintEqualToAnchor:box.bottomAnchor constant:-10],
        [col.leadingAnchor constraintEqualToAnchor:box.leadingAnchor constant:10],
        [col.trailingAnchor constraintEqualToAnchor:box.trailingAnchor constant:-10],
    ]];
    return box;
}

- (void)addFwd {
    self.pattern[@"precise"] = @NO; [self.pattern removeObjectForKey:@"feet"];
    self.pattern[@"exact"] = @NO;
    NSArray *last = self.fwd.lastObject ?: @[@10, @30, @2, @16, @0];
    if (self.fwd.count < 40) [self.fwd addObject:[last mutableCopy]];
    [self rebuildSteps];
    [self schedulePreview];
}
- (void)addRev {
    self.pattern[@"precise"] = @NO; [self.pattern removeObjectForKey:@"feet"];
    self.pattern[@"exact"] = @NO;
    NSArray *last = self.rev.lastObject ?: @[@8, @32, @2, @18, @0];
    if (self.rev.count < 40) [self.rev addObject:[last mutableCopy]];
    [self rebuildSteps];
    [self schedulePreview];
}

- (void)schedulePreview {
    [NSObject cancelPreviousPerformRequestsWithTarget:self selector:@selector(updatePreview) object:nil];
    [self performSelector:@selector(updatePreview) withObject:nil afterDelay:0.15];
}

- (void)updatePreview {
    if (!BFOilReady()) {
        self.stats.text = @"Preview shows up once the game has loaded a lane.";
        return;
    }
    NSDictionary *r = OilCompute([self.pattern[@"base"] intValue], self.fwd, self.rev, [self.pattern[@"drop"] intValue],
                                   [self.pattern[@"exact"] boolValue], [self.pattern[@"feet"] intValue], [self.pattern[@"precise"] boolValue]);
    if (!r) {
        self.stats.text = @"The game couldn't build this pattern. Try fewer or smaller steps.";
        return;
    }
    [self.preview layoutIfNeeded];
    CGSize sz = self.preview.bounds.size;
    if (sz.width < 10) sz = CGSizeMake(360, 96);
    self.preview.image = RenderPreview(r, sz);
    float far = 0;
    NSArray *fe = r[@"fwd"], *re = r[@"rev"];
    for (NSUInteger i = 0; i < self.fwdEnds.count && i < fe.count; i++) {
        float ft = [fe[i][4] floatValue];
        far = fmaxf(far, ft);
        self.fwdEnds[i].text = [NSString stringWithFormat:@"to %.1f ft", ft];
    }
    for (NSUInteger i = 0; i < self.revEnds.count && i < re.count; i++)
        self.revEnds[i].text = [NSString stringWithFormat:@"back to %.1f ft", [re[i][4] floatValue]];
    int loads = 0;
    for (NSArray *s in self.fwd) loads += [s[2] intValue];
    for (NSArray *s in self.rev) loads += [s[2] intValue];
    self.stats.text = [NSString stringWithFormat:@"Oil out to %.0f ft \u00B7 %d loads \u00B7 %lu forward, %lu reverse steps",
                       far, loads, (unsigned long)self.fwd.count, (unsigned long)self.rev.count];
}

- (BOOL)textFieldShouldReturn:(UITextField *)t { [t resignFirstResponder]; return YES; }

- (void)cancel {
    ODismiss(self.overlay);
    sEditor = nil;
}

- (void)save {
    NSString *name = [self.nameField.text stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
    self.pattern[@"name"] = name.length ? [name substringToIndex:MIN((NSUInteger)40, name.length)] : @"My pattern";
    self.pattern[@"fwd"] = CleanSteps(self.fwd);
    self.pattern[@"rev"] = CleanSteps(self.rev);
    NSDictionary *saved = [self.pattern copy];
    UpsertPattern(saved);
    ODismiss(self.overlay);
    if (self.onDone) self.onDone(saved);
    sEditor = nil;
}
@end

static void ImportKegelFile(void (^done)(NSDictionary *pattern, NSString *error));

#pragma mark - pattern library (+ QR share / import)

// A library row's columns: the dot, thumbnail and menu button keep their size; only the text column grows or
// shrinks (and wraps). Without this the dot label stretched in short rows (pushing the thumbnail right) and got
// squeezed into a "(" in long ones.
static void LibraryRowLayout(UIView *dot, UIView *thumb, UIView *texts, UIView *more) {
    dot.translatesAutoresizingMaskIntoConstraints = NO;
    [dot.widthAnchor constraintEqualToConstant:24].active = YES;
    if ([dot isKindOfClass:[UILabel class]]) ((UILabel *)dot).textAlignment = NSTextAlignmentCenter;
    for (UIView *v in @[dot, thumb, more ?: dot]) {
        [v setContentHuggingPriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];
        [v setContentCompressionResistancePriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];
    }
    [texts setContentHuggingPriority:UILayoutPriorityDefaultLow - 1 forAxis:UILayoutConstraintAxisHorizontal];
    [texts setContentCompressionResistancePriority:UILayoutPriorityDefaultLow forAxis:UILayoutConstraintAxisHorizontal];
    for (UIView *l in ((UIStackView *)texts).arrangedSubviews) {
        [l setContentHuggingPriority:UILayoutPriorityDefaultLow - 1 forAxis:UILayoutConstraintAxisHorizontal];
        [l setContentCompressionResistancePriority:UILayoutPriorityDefaultLow forAxis:UILayoutConstraintAxisHorizontal];
    }
}

@interface BFOilLibrary : NSObject <PHPickerViewControllerDelegate, AVCaptureMetadataOutputObjectsDelegate, UIGestureRecognizerDelegate>
@property (nonatomic, strong) UIView *overlay, *card, *scanOverlay;
@property (nonatomic, strong) UIStackView *list;
@property (nonatomic, strong) UILabel *status;
@property (nonatomic, strong) AVCaptureSession *session;
@property (nonatomic, strong) NSCache *thumbs;
@property (nonatomic) BOOL showing;
+ (instancetype)shared;
- (void)show;
@end

@implementation BFOilLibrary

+ (instancetype)shared {
    static BFOilLibrary *l;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ l = [BFOilLibrary new]; l.thumbs = [NSCache new]; });
    return l;
}

- (void)show {
    if (self.showing) return;
    UIView *overlay, *card;
    UIStackView *stack = OSheet(&overlay, &card, YES);
    self.overlay = overlay;
    self.card = card;
    UITapGestureRecognizer *tap = [[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(outsideTap:)];
    tap.cancelsTouchesInView = NO;
    [overlay addGestureRecognizer:tap];
    UISwipeGestureRecognizer *up = [[UISwipeGestureRecognizer alloc] initWithTarget:self action:@selector(hide)];
    up.direction = UISwipeGestureRecognizerDirectionUp;
    [card addGestureRecognizer:up];

    UIButton *close = [UIButton buttonWithType:UIButtonTypeSystem];
    [close setTitle:@"\u2715" forState:UIControlStateNormal];
    [close setTitleColor:ODim(0.7) forState:UIControlStateNormal];
    close.titleLabel.font = OFont(20, UIFontWeightBold);
    [close addTarget:self action:@selector(hide) forControlEvents:UIControlEventTouchUpInside];
    [stack addArrangedSubview:OStack(@[OLabel(@"Custom oil", 22, UIFontWeightHeavy, UIColor.whiteColor), [UIView new], close], UILayoutConstraintAxisHorizontal, 8)];
    self.status = OLabel(@"", 13, UIFontWeightSemibold, OYellow());
    [stack addArrangedSubview:self.status];
    [stack addArrangedSubview:OLabel(@"Pick a pattern, then start practice with any pattern in the game's list: your custom oil replaces it on the lane. Practice only. Tap the \u22EF button on a pattern to edit, share, duplicate or delete it.",
                                     12, UIFontWeightRegular, ODim(0.55))];
    [stack addArrangedSubview:OLegend()];
    self.list = OStack(nil, UILayoutConstraintAxisVertical, 8);
    [stack addArrangedSubview:self.list];
    UIButton *add = OButton(@"+ New pattern", YES, self, @selector(newPattern));
    [stack addArrangedSubview:add];
    UIStackView *imports = OStack(@[OButton(@"Scan QR", NO, self, @selector(scan)), OButton(@"From photo", NO, self, @selector(photo)),
                                    OButton(@"Paste code", NO, self, @selector(paste))], UILayoutConstraintAxisHorizontal, 8);
    imports.distribution = UIStackViewDistributionFillEqually;
    [stack addArrangedSubview:imports];
    [stack addArrangedSubview:OButton(@"\U0001F4C2  Import a Kegel pattern file", NO, self, @selector(kegelFile))];
    [stack addArrangedSubview:OLabel(@"From the Kegel Pattern Library app or website: pick the downloaded pattern sheet (.pdf) or .zip (or the .Pattern / .txt inside). Imports the steps, distances and drop brush.",
                                     11, UIFontWeightRegular, ODim(0.45))];
    [self reload];
    self.showing = YES;
    OPresent(overlay, card, YES);
}

- (void)outsideTap:(UITapGestureRecognizer *)g {
    if (![self.card pointInside:[g locationInView:self.card] withEvent:nil]) [self hide];
}

- (void)hide {
    if (!self.showing) return;
    self.showing = NO;
    ODismiss(self.overlay);
}

- (UIImage *)thumbFor:(NSDictionary *)p {
    NSString *key = [NSString stringWithFormat:@"%@|%@|%@|%@|%@|%@", p[@"id"], p[@"base"], p[@"drop"], p[@"exact"], p[@"fwd"], p[@"rev"]];
    UIImage *img = [self.thumbs objectForKey:key];
    if (img || !BFOilReady()) return img;
    NSDictionary *r = OilCompute([p[@"base"] intValue], p[@"fwd"], p[@"rev"], [p[@"drop"] intValue], [p[@"exact"] boolValue],
                                   [p[@"feet"] intValue], [p[@"precise"] boolValue]);
    img = r ? RenderPreview(r, CGSizeMake(120, 34)) : nil;
    if (img) [self.thumbs setObject:img forKey:key];
    return img;
}

- (UIView *)row:(NSDictionary *)p {
    BOOL active = p ? [p[@"id"] isEqualToString:ActiveId()] : ActiveId() == nil || !PatternById(ActiveId());
    UIView *box = [UIView new];
    box.backgroundColor = active ? [OYellow() colorWithAlphaComponent:0.16] : ODim(0.05);
    box.layer.cornerRadius = 14;
    box.layer.borderWidth = active ? 1.5 : 0;
    box.layer.borderColor = OYellow().CGColor;
    UILabel *dot = OLabel(active ? @"\u25C9" : @"\u25CB", 20, UIFontWeightBold, active ? OYellow() : ODim(0.4));
    UIImageView *thumb = [UIImageView new];
    thumb.layer.cornerRadius = 6;
    thumb.clipsToBounds = YES;
    thumb.backgroundColor = [UIColor colorWithRed:0.86 green:0.70 blue:0.50 alpha:1];
    thumb.image = p ? [self thumbFor:p] : nil;
    [thumb.widthAnchor constraintEqualToConstant:p ? 96 : 0].active = YES;
    [thumb.heightAnchor constraintEqualToConstant:30].active = YES;
    thumb.hidden = !p;
    int loads = 0;
    for (NSArray *s in p[@"fwd"]) loads += [s[2] intValue];
    for (NSArray *s in p[@"rev"]) loads += [s[2] intValue];
    UILabel *name = OLabel(p ? p[@"name"] : @"Off: the game's pattern", 15, UIFontWeightBold, UIColor.whiteColor);
    NSString *subText = !p ? @"No custom oil"
        : [p[@"collection"] boolValue] ? [NSString stringWithFormat:@"%@ \u00B7 %@ ft \u00B7 %@ mL", p[@"event"], p[@"feet"], p[@"ml"]]
        : [NSString stringWithFormat:@"%lu forward \u00B7 %lu reverse \u00B7 %d loads", (unsigned long)[p[@"fwd"] count], (unsigned long)[p[@"rev"] count], loads];
    UILabel *sub = OLabel(subText, 11, UIFontWeightSemibold, ODim(0.5));
    UIStackView *texts = OStack(@[name, sub], UILayoutConstraintAxisVertical, 1);
    NSMutableArray *views = [NSMutableArray arrayWithObjects:dot, thumb, texts, nil];
    if (p) {
        UIButton *more = [UIButton buttonWithType:UIButtonTypeSystem];
        [more setImage:[UIImage systemImageNamed:@"ellipsis.circle" withConfiguration:[UIImageSymbolConfiguration configurationWithPointSize:24 weight:UIImageSymbolWeightSemibold]] forState:UIControlStateNormal];
        more.tintColor = OYellow();
        more.accessibilityLabel = @"Edit, share, duplicate or delete";
        [more.widthAnchor constraintEqualToConstant:44].active = YES;
        [more.heightAnchor constraintEqualToConstant:44].active = YES;
        objc_setAssociatedObject(more, "bpPattern", p, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        [more addTarget:self action:@selector(moreTapped:) forControlEvents:UIControlEventTouchUpInside];
        [views addObject:more];
    }
    LibraryRowLayout(dot, thumb, texts, views.count > 3 ? views.lastObject : nil);
    UIStackView *row = OStack(views, UILayoutConstraintAxisHorizontal, 10);
    row.alignment = UIStackViewAlignmentCenter;
    row.translatesAutoresizingMaskIntoConstraints = NO;
    [box addSubview:row];
    [NSLayoutConstraint activateConstraints:@[
        [row.topAnchor constraintEqualToAnchor:box.topAnchor constant:10],
        [row.bottomAnchor constraintEqualToAnchor:box.bottomAnchor constant:-10],
        [row.leadingAnchor constraintEqualToAnchor:box.leadingAnchor constant:12],
        [row.trailingAnchor constraintEqualToAnchor:box.trailingAnchor constant:-6],
    ]];
    UITapGestureRecognizer *pick = [[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(pickRow:)];
    pick.delegate = self;                          // so taps on the menu button reach the button
    [box addGestureRecognizer:pick];
    box.accessibilityIdentifier = p[@"id"] ?: @"";
    return box;
}

- (void)moreTapped:(UIButton *)b {
    NSDictionary *p = objc_getAssociatedObject(b, "bpPattern");
    if (!p) return;
    __weak BFOilLibrary *weak = self;
    BOOL builtIn = [p[@"collection"] boolValue];
    NSMutableArray *items = [NSMutableArray array];
    if (!builtIn) [items addObject:@{ @"title": @"\u270E  Edit", @"action": ^{
        [BFOilEditor editPattern:p done:^(NSDictionary *s) { [weak reload]; }];
    } }];
    [items addObject:@{ @"title": @"\u2B06\uFE0E  Share / export QR code", @"action": ^{ [weak share:p]; } }];
    [items addObject:@{ @"title": @"\u2398  Copy code", @"action": ^{
        UIPasteboard.generalPasteboard.string = EncodePattern(p);
        OToast(@"Code copied");
    } }];
    [items addObject:@{ @"title": builtIn ? @"\u29C9  Make an editable copy" : @"\u29C9  Duplicate", @"action": ^{
        NSMutableDictionary *c = [p mutableCopy];
        c[@"id"] = NSUUID.UUID.UUIDString;
        c[@"name"] = builtIn ? [NSString stringWithFormat:@"%@ (my copy)", p[@"name"]] : [NSString stringWithFormat:@"%@ copy", p[@"name"]];
        [c removeObjectForKey:@"collection"];
        UpsertPattern(c);
        [weak reload];
        if (builtIn) [BFOilEditor editPattern:c done:^(NSDictionary *s) { [weak reload]; }];
    } }];
    if (!builtIn) [items addObject:@{ @"title": @"\u2715  Delete", @"destructive": @YES, @"confirm": @YES, @"action": ^{ [weak remove:p]; } }];
    OChoose(p[@"name"], builtIn ? [NSString stringWithFormat:@"BowlingPlus collection \u00B7 %@", p[@"event"]] : nil, items);
}

- (BOOL)gestureRecognizer:(UIGestureRecognizer *)g shouldReceiveTouch:(UITouch *)touch {
    for (UIView *v = touch.view; v && v != g.view; v = v.superview)
        if ([v isKindOfClass:[UIControl class]]) return NO;
    return YES;
}

- (void)pickRow:(UITapGestureRecognizer *)g {
    NSString *pid = g.view.accessibilityIdentifier;
    SetActiveId(pid.length ? pid : nil);
    [[UIImpactFeedbackGenerator new] impactOccurred];
    [self reload];
}

- (void)reload {
    for (UIView *v in self.list.arrangedSubviews) [v removeFromSuperview];
    [self.list addArrangedSubview:[self row:nil]];
    [self.list addArrangedSubview:OLabel(@"BOWLINGPLUS COLLECTION", 11, UIFontWeightHeavy, ODim(0.45))];
    for (NSDictionary *p in BFOilCollection()) [self.list addArrangedSubview:[self row:p]];
    [self.list addArrangedSubview:OLabel(@"MY PATTERNS", 11, UIFontWeightHeavy, ODim(0.45))];
    NSArray *mine = LoadPatterns();
    for (NSDictionary *p in mine) [self.list addArrangedSubview:[self row:p]];
    if (!mine.count) [self.list addArrangedSubview:OLabel(@"None yet. Tap + New pattern, or import one with a QR code.", 12, UIFontWeightRegular, ODim(0.45))];
    NSDictionary *act = PatternById(ActiveId());
    NSString *st = NS(BFOilStatusLine());
    self.status.text = act ? [NSString stringWithFormat:@"On the lane in practice: %@", act[@"name"]]
                           : (st.length ? st : @"Using the game's patterns");
}

- (void)newPattern {
    __weak BFOilLibrary *weak = self;
    [BFOilEditor editPattern:nil done:^(NSDictionary *s) {
        SetActiveId(s[@"id"]);
        [weak reload];
    }];
}

- (void)remove:(NSDictionary *)p {
    NSMutableArray *all = LoadPatterns();
    [all filterUsingPredicate:[NSPredicate predicateWithBlock:^BOOL(NSDictionary *q, NSDictionary *b) { return ![q[@"id"] isEqualToString:p[@"id"]]; }]];
    SavePatterns(all);
    if ([p[@"id"] isEqualToString:ActiveId()]) SetActiveId(nil);
    OToast([NSString stringWithFormat:@"Deleted \"%@\"", p[@"name"]]);
    [self reload];
}

#pragma mark share

- (void)share:(NSDictionary *)p {
    NSString *code = EncodePattern(p);
    CIFilter *f = [CIFilter filterWithName:@"CIQRCodeGenerator"];
    [f setValue:[code dataUsingEncoding:NSUTF8StringEncoding] forKey:@"inputMessage"];
    [f setValue:@"M" forKey:@"inputCorrectionLevel"];
    CIImage *qr = [f.outputImage imageByApplyingTransform:CGAffineTransformMakeScale(12, 12)];
    CGImageRef cg = qr ? [[CIContext context] createCGImage:qr fromRect:qr.extent] : NULL;
    UIImage *img = cg ? [UIImage imageWithCGImage:cg] : nil;
    if (cg) CGImageRelease(cg);
    UIView *overlay, *card;
    UIStackView *stack = OSheet(&overlay, &card, NO);
    UILabel *t = OLabel(p[@"name"], 20, UIFontWeightHeavy, UIColor.whiteColor);
    t.textAlignment = NSTextAlignmentCenter;
    [stack addArrangedSubview:t];
    UIImageView *iv = [[UIImageView alloc] initWithImage:img];
    iv.contentMode = UIViewContentModeScaleAspectFit;
    iv.backgroundColor = UIColor.whiteColor;
    iv.layer.cornerRadius = 14;
    iv.clipsToBounds = YES;
    [iv.heightAnchor constraintEqualToConstant:260].active = YES;
    [stack addArrangedSubview:iv];
    [stack addArrangedSubview:OLabel(@"Friends with BowlingPlus: shake \u2192 Custom oil \u2192 Scan QR (or From photo with a screenshot).", 12, UIFontWeightRegular, ODim(0.55))];
    UIButton *shareB = OButton(@"Share", YES, nil, nil), *copyB = OButton(@"Copy code", NO, nil, nil), *done = OButton(@"Done", NO, nil, nil);
    [shareB addAction:[UIAction actionWithHandler:^(UIAction *a) {
        NSMutableArray *items = [NSMutableArray arrayWithObject:code];
        if (img) [items insertObject:img atIndex:0];
        UIActivityViewController *avc = [[UIActivityViewController alloc] initWithActivityItems:items applicationActivities:nil];
        avc.completionWithItemsHandler = ^(UIActivityType t, BOOL done, NSArray *r, NSError *e) { ODonePresenting(); };
        OPresentVC(avc);
    }] forControlEvents:UIControlEventTouchUpInside];
    [copyB addAction:[UIAction actionWithHandler:^(UIAction *a) {
        UIPasteboard.generalPasteboard.string = code;
        OToast(@"Code copied");
    }] forControlEvents:UIControlEventTouchUpInside];
    [done addAction:[UIAction actionWithHandler:^(UIAction *a) { ODismiss(overlay); }] forControlEvents:UIControlEventTouchUpInside];
    UIStackView *btns = OStack(@[shareB, copyB, done], UILayoutConstraintAxisHorizontal, 8);
    btns.distribution = UIStackViewDistributionFillEqually;
    [stack addArrangedSubview:btns];
    OPresent(overlay, card, NO);
}

#pragma mark import

- (void)importCode:(NSString *)code {
    NSDictionary *p = DecodePattern(code);
    if (!p) { OToast(@"That isn't a BowlingPlus oil pattern code"); return; }
    UpsertPattern(p);
    OToast([NSString stringWithFormat:@"Imported \"%@\"", p[@"name"]]);
    [self reload];
}

- (void)paste { [self importCode:UIPasteboard.generalPasteboard.string]; }

- (void)kegelFile {
    __weak BFOilLibrary *weak = self;
    ImportKegelFile(^(NSDictionary *p, NSString *error) {
        if (!p) { OToast(error); return; }
        UpsertPattern(p);
        SetActiveId(p[@"id"]);
        OToast([NSString stringWithFormat:@"Imported \"%@\" from Kegel", p[@"name"]]);
        [weak reload];
    });
}

- (void)photo {
    PHPickerConfiguration *cfg = [PHPickerConfiguration new];
    cfg.filter = [PHPickerFilter imagesFilter];
    cfg.selectionLimit = 1;
    PHPickerViewController *picker = [[PHPickerViewController alloc] initWithConfiguration:cfg];
    picker.delegate = self;
    OPresentVC(picker);
}

- (void)picker:(PHPickerViewController *)picker didFinishPicking:(NSArray<PHPickerResult *> *)results {
    [picker dismissViewControllerAnimated:YES completion:^{ ODonePresenting(); }];
    NSItemProvider *ip = results.firstObject.itemProvider;
    if (![ip canLoadObjectOfClass:[UIImage class]]) return;
    [ip loadObjectOfClass:[UIImage class] completionHandler:^(id<NSItemProviderReading> obj, NSError *err) {
        UIImage *img = (UIImage *)obj;
        CIImage *ci = img.CGImage ? [CIImage imageWithCGImage:img.CGImage] : nil;
        CIDetector *d = [CIDetector detectorOfType:CIDetectorTypeQRCode context:nil options:@{ CIDetectorAccuracy: CIDetectorAccuracyHigh }];
        NSString *found = nil;
        for (CIFeature *f in (ci ? [d featuresInImage:ci] : @[]))
            if ([f isKindOfClass:[CIQRCodeFeature class]] && [((CIQRCodeFeature *)f).messageString hasPrefix:kCodePrefix]) found = ((CIQRCodeFeature *)f).messageString;
        dispatch_async(dispatch_get_main_queue(), ^{
            if (found) [self importCode:found]; else OToast(@"No oil pattern QR code in that picture");
        });
    }];
}

- (void)scan {
    AVAuthorizationStatus st = [AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeVideo];
    if (st == AVAuthorizationStatusNotDetermined) {
        [AVCaptureDevice requestAccessForMediaType:AVMediaTypeVideo completionHandler:^(BOOL granted) {
            dispatch_async(dispatch_get_main_queue(), ^{ if (granted) [self scan]; });
        }];
        return;
    }
    if (st != AVAuthorizationStatusAuthorized) { OToast(@"Camera access is off for this app (Settings)"); return; }
    AVCaptureDevice *cam = [AVCaptureDevice defaultDeviceWithMediaType:AVMediaTypeVideo];
    AVCaptureDeviceInput *in = cam ? [AVCaptureDeviceInput deviceInputWithDevice:cam error:nil] : nil;
    if (!in) { OToast(@"No camera available"); return; }
    AVCaptureSession *s = [AVCaptureSession new];
    AVCaptureMetadataOutput *out = [AVCaptureMetadataOutput new];
    if (![s canAddInput:in] || ![s canAddOutput:out]) return;
    [s addInput:in];
    [s addOutput:out];
    [out setMetadataObjectsDelegate:self queue:dispatch_get_main_queue()];
    if ([out.availableMetadataObjectTypes containsObject:AVMetadataObjectTypeQRCode]) out.metadataObjectTypes = @[AVMetadataObjectTypeQRCode];
    UIWindow *w = OHostWindow();
    UIView *ov = [[UIView alloc] initWithFrame:w.bounds];
    ov.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    ov.backgroundColor = UIColor.blackColor;
    AVCaptureVideoPreviewLayer *pl = [AVCaptureVideoPreviewLayer layerWithSession:s];
    pl.frame = ov.bounds;
    pl.videoGravity = AVLayerVideoGravityResizeAspectFill;
    [ov.layer addSublayer:pl];
    UILabel *hint = OLabel(@"Point at an oil pattern QR code", 17, UIFontWeightBold, UIColor.whiteColor);
    hint.textAlignment = NSTextAlignmentCenter;
    UIButton *cancel = OButton(@"Cancel", YES, self, @selector(stopScan));
    UIStackView *bar = OStack(@[hint, cancel], UILayoutConstraintAxisVertical, 12);
    bar.translatesAutoresizingMaskIntoConstraints = NO;
    [ov addSubview:bar];
    [NSLayoutConstraint activateConstraints:@[
        [bar.leadingAnchor constraintEqualToAnchor:ov.leadingAnchor constant:24],
        [bar.trailingAnchor constraintEqualToAnchor:ov.trailingAnchor constant:-24],
        [bar.bottomAnchor constraintEqualToAnchor:ov.safeAreaLayoutGuide.bottomAnchor constant:-24],
    ]];
    [w addSubview:ov];
    self.scanOverlay = ov;
    self.session = s;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{ [s startRunning]; });
}

- (void)stopScan {
    AVCaptureSession *s = self.session;
    self.session = nil;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{ [s stopRunning]; });
    [self.scanOverlay removeFromSuperview];
    self.scanOverlay = nil;
}

- (void)captureOutput:(AVCaptureOutput *)output didOutputMetadataObjects:(NSArray<__kindof AVMetadataObject *> *)objects fromConnection:(AVCaptureConnection *)c {
    for (AVMetadataObject *o in objects) {
        if (![o isKindOfClass:[AVMetadataMachineReadableCodeObject class]]) continue;
        NSString *v = ((AVMetadataMachineReadableCodeObject *)o).stringValue;
        if (![v hasPrefix:kCodePrefix] || !self.session) continue;
        [[UINotificationFeedbackGenerator new] notificationOccurred:UINotificationFeedbackTypeSuccess];
        [self stopScan];
        [self importCode:v];
        return;
    }
}
@end

#pragma mark - the game mode sheet (1.7.5)

static NSString *const kModeNames[4] = { @"Normal", @"Invisible oil", @"9-pin no-tap", @"Ramps & obstacles" };
static NSString *const kModeIcons[4] = { @"\U0001F3B3", @"\U0001F441", @"9️⃣", @"\U0001F6F9" };

@interface BFModeSheet : NSObject
@property (nonatomic, strong) UIView *overlay, *card;
@property (nonatomic) BOOL showing;
@end

@implementation BFModeSheet
+ (instancetype)shared { static BFModeSheet *s; static dispatch_once_t o; dispatch_once(&o, ^{ s = [BFModeSheet new]; }); return s; }

static NSString *ModeHelp(int m) {
    switch (m) {
        case 1: return @"The oil is hidden and each game plays a random unlocked pattern. Read the lane like the real thing.";
        case 2: return @"9 or more on a full rack counts as a strike.";
        case 3: {
            NSString *best = gBF.rampsBest > 0 ? [NSString stringWithFormat:@" Best game: %d.", gBF.rampsBest] : @"";
            return [NSString stringWithFormat:@"Every frame gets a random lane: ramps to roll over, barstools to miss or gates to get through. Miss the ramp, or hit a stool or a gate, and the shot scores 0. In the 10th frame a ramp may slide across the lane. Pick which ones you get in the menu (Game modes).%@", best];
        }
    }
    return @"The game as it comes, with your other BowlingPlus settings.";
}

- (void)show {
    if (self.showing) return;
    UIView *overlay, *card;
    UIStackView *stack = OSheet(&overlay, &card, YES);
    self.overlay = overlay;
    self.card = card;
    UIButton *close = [UIButton buttonWithType:UIButtonTypeSystem];
    [close setTitle:@"✕" forState:UIControlStateNormal];
    [close setTitleColor:ODim(0.7) forState:UIControlStateNormal];
    close.titleLabel.font = OFont(20, UIFontWeightBold);
    [close addTarget:self action:@selector(hide) forControlEvents:UIControlEventTouchUpInside];
    [stack addArrangedSubview:OStack(@[OLabel(@"Game mode", 22, UIFontWeightHeavy, UIColor.whiteColor), [UIView new], close], UILayoutConstraintAxisHorizontal, 8)];
    [stack addArrangedSubview:OLabel(@"Practice only. Picking a mode starts the game again at frame 1.", 12, UIFontWeightRegular, ODim(0.55))];
    int now = BFGameModeNow();
    for (int m = 0; m < 4; m++) {
        UIButton *b = [UIButton buttonWithType:UIButtonTypeCustom];
        b.tag = m;
        b.backgroundColor = m == now ? OYellow() : ODim(0.08);
        b.layer.cornerRadius = 14;
        [b addTarget:self action:@selector(pick:) forControlEvents:UIControlEventTouchUpInside];
        UIColor *fg = m == now ? [UIColor colorWithWhite:0.08 alpha:1] : UIColor.whiteColor;
        UILabel *t = OLabel([NSString stringWithFormat:@"%@  %@%@", kModeIcons[m], kModeNames[m], m == now ? @"  ✓" : @""], 16, UIFontWeightHeavy, fg);
        UILabel *h = OLabel(ModeHelp(m), 12, UIFontWeightRegular, m == now ? [UIColor colorWithWhite:0.15 alpha:1] : ODim(0.55));
        UIStackView *col = OStack(@[t, h], UILayoutConstraintAxisVertical, 3);
        col.userInteractionEnabled = NO;
        col.translatesAutoresizingMaskIntoConstraints = NO;
        [b addSubview:col];
        [NSLayoutConstraint activateConstraints:@[
            [col.topAnchor constraintEqualToAnchor:b.topAnchor constant:11],
            [col.bottomAnchor constraintEqualToAnchor:b.bottomAnchor constant:-11],
            [col.leadingAnchor constraintEqualToAnchor:b.leadingAnchor constant:14],
            [col.trailingAnchor constraintEqualToAnchor:b.trailingAnchor constant:-14],
        ]];
        [stack addArrangedSubview:b];
    }
    UITapGestureRecognizer *tap = [[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(outside:)];
    tap.cancelsTouchesInView = NO;
    [overlay addGestureRecognizer:tap];
    self.showing = YES;
    OPresent(overlay, card, YES);
}
- (void)outside:(UITapGestureRecognizer *)g { if (![self.card pointInside:[g locationInView:self.card] withEvent:nil]) [self hide]; }
- (void)hide { if (!self.showing) return; self.showing = NO; ODismiss(self.overlay); }
- (void)pick:(UIButton *)b {
    int m = (int)b.tag;
    [self hide];
    BFGameModeSelect(m);
    OToast([NSString stringWithFormat:@"%@: starting again at frame 1", kModeNames[m]]);
}
@end

#pragma mark - the pull-down tabs on the practice pattern screen

@interface BFOilTab : NSObject
@property (nonatomic, strong) UIButton *tab, *modeTab;
@property (nonatomic, strong) NSTimer *timer;
@end

static UIButton *TabButton(NSString *title, BOOL filled, id target, SEL action) {
    UIButton *b = OButton(title, filled, target, action);
    b.titleLabel.font = OFont(14, UIFontWeightHeavy);
    b.contentEdgeInsets = UIEdgeInsetsMake(7, 16, 7, 16);
    b.layer.cornerRadius = 16;
    b.layer.shadowColor = UIColor.blackColor.CGColor;
    b.layer.shadowOpacity = 0.4;
    b.layer.shadowRadius = 6;
    b.layer.shadowOffset = CGSizeMake(0, 3);
    b.translatesAutoresizingMaskIntoConstraints = NO;
    if (!filled) b.backgroundColor = [UIColor colorWithRed:0.10 green:0.11 blue:0.14 alpha:0.94];
    return b;
}

@implementation BFOilTab
- (void)tick {
    UIWindow *w = OHostWindow();
    // not while the menu or its pickers are open: it would sit over them (it comes to the front every half second)
    BOOL show = w && BFPracticeLobbyOpen() && !BFMenuVisible() && !BFMenuPickerVisible() && ![BFOilLibrary shared].showing && !sEditor && ![BFModeSheet shared].showing;
    if (!show) { [self.tab removeFromSuperview]; [self.modeTab removeFromSuperview]; return; }
    if (!self.tab) {
        self.tab = TabButton(@"\U0001F6E2 Custom oil ▾", YES, self, @selector(open));
        UISwipeGestureRecognizer *down = [[UISwipeGestureRecognizer alloc] initWithTarget:self action:@selector(open)];
        down.direction = UISwipeGestureRecognizerDirectionDown;
        [self.tab addGestureRecognizer:down];
    }
    if (!self.modeTab) self.modeTab = TabButton(@"", NO, self, @selector(openModes));
    NSDictionary *act = PatternById(ActiveId());
    [self.tab setTitle:act ? [NSString stringWithFormat:@"\U0001F6E2 %@ ▾", act[@"name"]] : @"\U0001F6E2 Custom oil ▾" forState:UIControlStateNormal];
    int m = BFGameModeNow();
    [self.modeTab setTitle:[NSString stringWithFormat:@"\U0001F3B2 Mode: %@ ▾", kModeNames[m]] forState:UIControlStateNormal];
    if (self.tab.superview != w) {
        [self.tab removeFromSuperview];
        [w addSubview:self.tab];
        [NSLayoutConstraint activateConstraints:@[
            [self.tab.centerXAnchor constraintEqualToAnchor:w.centerXAnchor],
            [self.tab.topAnchor constraintEqualToAnchor:w.safeAreaLayoutGuide.topAnchor constant:2],
            [self.tab.widthAnchor constraintLessThanOrEqualToAnchor:w.widthAnchor constant:-120],
        ]];
    }
    if (self.modeTab.superview != w) {
        [self.modeTab removeFromSuperview];
        [w addSubview:self.modeTab];
        [NSLayoutConstraint activateConstraints:@[
            [self.modeTab.centerXAnchor constraintEqualToAnchor:w.centerXAnchor],
            [self.modeTab.topAnchor constraintEqualToAnchor:self.tab.bottomAnchor constant:6],
            [self.modeTab.widthAnchor constraintLessThanOrEqualToAnchor:w.widthAnchor constant:-120],
        ]];
    }
    [w bringSubviewToFront:self.tab];
    [w bringSubviewToFront:self.modeTab];
}
- (void)open {
    [self.tab removeFromSuperview];
    [self.modeTab removeFromSuperview];
    [[BFOilLibrary shared] show];
}
- (void)openModes {
    [self.tab removeFromSuperview];
    [self.modeTab removeFromSuperview];
    [[BFModeSheet shared] show];
}
@end

#pragma mark - the loft slider (holding the ball, Practice)

// A vertical slider on the left edge while you hold the ball: 0 (the game's own release) up to BF_MAX_LOFT feet,
// in half-foot steps. Double-tap it for 0. The value is kept (saved) until you change it.
@interface BFLoftSlider : UIView
@property (nonatomic) float value;                 // feet
@property (nonatomic) float startValue;            // ...when the last touch began (a swipe that puts the panel away undoes it)
@property (nonatomic) CFTimeInterval beganAt;
@property (nonatomic) BOOL touching;
@property (nonatomic, copy) void (^changed)(BOOL done);
@end

@implementation BFLoftSlider
- (instancetype)initWithFrame:(CGRect)f {
    if ((self = [super initWithFrame:f])) {
        self.backgroundColor = UIColor.clearColor;
        UITapGestureRecognizer *two = [[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(reset)];
        two.numberOfTapsRequired = 2;
        [self addGestureRecognizer:two];
    }
    return self;
}
- (void)reset { self.value = 0; [self setNeedsDisplay]; if (self.changed) self.changed(YES); }
- (CGRect)track { return CGRectMake(CGRectGetMidX(self.bounds) - 5, 14, 10, self.bounds.size.height - 28); }
- (void)drawRect:(CGRect)r {
    CGRect t = [self track];
    [[UIColor colorWithWhite:1 alpha:0.18] setFill];
    [[UIBezierPath bezierPathWithRoundedRect:t cornerRadius:5] fill];
    float frac = self.value / (float)BF_MAX_LOFT;
    CGFloat y = CGRectGetMaxY(t) - frac * t.size.height;
    [OAccent() setFill];
    [[UIBezierPath bezierPathWithRoundedRect:CGRectMake(t.origin.x, y, t.size.width, CGRectGetMaxY(t) - y) cornerRadius:5] fill];
    for (int ft = 4; ft < BF_MAX_LOFT; ft += 4) {   // a tick every 4 ft
        CGFloat ty = CGRectGetMaxY(t) - (float)ft / BF_MAX_LOFT * t.size.height;
        [[UIColor colorWithWhite:1 alpha:0.35] setFill];
        UIRectFill(CGRectMake(t.origin.x - 5, ty - 0.5, 4, 1));
    }
    [OYellow() setFill];
    [[UIBezierPath bezierPathWithOvalInRect:CGRectMake(CGRectGetMidX(t) - 12, y - 12, 24, 24)] fill];
}
- (void)track:(UITouch *)touch done:(BOOL)done {
    CGRect t = [self track];
    CGFloat y = [touch locationInView:self].y;
    float frac = (float)((CGRectGetMaxY(t) - y) / t.size.height);
    frac = fmaxf(0, fminf(1, frac));
    float v = roundf(frac * BF_MAX_LOFT * 2) / 2;
    if (v != self.value || done) {
        self.value = v;
        [self setNeedsDisplay];
        if (self.changed) self.changed(done);
    }
}
- (void)touchesBegan:(NSSet<UITouch *> *)t withEvent:(UIEvent *)e { self.startValue = self.value; self.beganAt = CACurrentMediaTime(); self.touching = YES; [self track:t.anyObject done:NO]; }
- (void)touchesMoved:(NSSet<UITouch *> *)t withEvent:(UIEvent *)e { [self track:t.anyObject done:NO]; }
- (void)touchesEnded:(NSSet<UITouch *> *)t withEvent:(UIEvent *)e { self.touching = NO; [self track:t.anyObject done:YES]; }
- (void)touchesCancelled:(NSSet<UITouch *> *)t withEvent:(UIEvent *)e { self.touching = NO; if (self.changed) self.changed(YES); }
@end

// Watches every touch on the game's window without taking part: it never recognizes, never cancels or delays the game's
// touches, and only reports a finger going down (outside the LOFT panel) and the last finger coming up. The game hides
// its own buttons the moment a throw's swipe starts; the LOFT panel goes with them.
@interface BFTouchWatch : UIGestureRecognizer
@property (nonatomic, copy) void (^down)(UITouch *touch);
@property (nonatomic, copy) void (^up)(void);
@end

@implementation BFTouchWatch
- (instancetype)init {
    if ((self = [super initWithTarget:nil action:nil])) {
        self.cancelsTouchesInView = NO;
        self.delaysTouchesBegan = NO;
        self.delaysTouchesEnded = NO;
    }
    return self;
}
- (BOOL)canPreventGestureRecognizer:(UIGestureRecognizer *)g { return NO; }
- (BOOL)canBePreventedByGestureRecognizer:(UIGestureRecognizer *)g { return NO; }
- (void)touchesBegan:(NSSet<UITouch *> *)t withEvent:(UIEvent *)e { if (self.down) self.down(t.anyObject); }
- (void)touchesMoved:(NSSet<UITouch *> *)t withEvent:(UIEvent *)e {}
- (void)lift:(UIEvent *)e {
    for (UITouch *x in e.allTouches) if (x.phase != UITouchPhaseEnded && x.phase != UITouchPhaseCancelled) return;   // fingers still down
    if (self.up) self.up();
    self.state = UIGestureRecognizerStateFailed;   // back to "possible" for the next touch
}
- (void)touchesEnded:(NSSet<UITouch *> *)t withEvent:(UIEvent *)e { [self lift:e]; }
- (void)touchesCancelled:(NSSet<UITouch *> *)t withEvent:(UIEvent *)e { [self lift:e]; }
@end

// The Quick bar (the LOFT panel up to 1.7.7): on the right edge while you hold the ball in Practice. Which buttons it has
// is chosen in the menu (gBF.quickItems); src/QuickBar.h says which of them can show now.
@interface BFLoftHud : NSObject <UIGestureRecognizerDelegate>
@property (nonatomic, strong) UIView *box;
@property (nonatomic, strong) BFTouchWatch *watch;
@property (nonatomic) BOOL fingerDown;
@property (nonatomic) CFTimeInterval fingerUpAt;
@property (nonatomic, strong) UIButton *stats, *backup, *close, *reoil, *wipe, *pins, *racks;   // the Quick bar's buttons (src/QuickBar.h; racks: 2.0.1, at the rack)
@property (nonatomic, strong) UIView *loftTitle;
@property (nonatomic) CFTimeInterval reoilAt;   // "DONE" for a moment after Re-oil now
@property (nonatomic) CFTimeInterval panAt;
@property (nonatomic, strong) UIView *handle;      // "Swipe in from the right": the grip at the edge while it's tucked away
@property (nonatomic) BOOL out;                    // ...swiped in (until swiped away, or the ball is thrown)
@property (nonatomic, strong) UILabel *value;
@property (nonatomic, strong) BFLoftSlider *slider;
@property (nonatomic, strong) NSTimer *timer;
@end

static NSString *LoftText(float ft) { return ft < 0.25f ? @"Off" : [NSString stringWithFormat:@"%g ft", ft]; }

@implementation BFLoftHud
- (void)build {
    UIView *box = [UIView new];
    box.translatesAutoresizingMaskIntoConstraints = NO;
    box.backgroundColor = [UIColor colorWithRed:0.08 green:0.09 blue:0.11 alpha:0.82];
    box.layer.cornerRadius = 18;
    box.layer.borderWidth = 1;
    box.layer.borderColor = ODim(0.10).CGColor;
    UILabel *title = OLabel(@"LOFT", 11, UIFontWeightHeavy, OYellow());
    title.textAlignment = NSTextAlignmentCenter;
    self.value = OLabel(@"", 13, UIFontWeightBold, UIColor.whiteColor);
    self.value.textAlignment = NSTextAlignmentCenter;
    self.value.adjustsFontSizeToFitWidth = YES;
    self.slider = [[BFLoftSlider alloc] initWithFrame:CGRectZero];
    self.slider.translatesAutoresizingMaskIntoConstraints = NO;
    __weak BFLoftHud *weak = self;
    self.slider.changed = ^(BOOL done) {
        gBF.loftFt = weak.slider.value;
        weak.value.text = LoftText(gBF.loftFt);
        if (done) BFSaveConfig();
    };
    self.stats = [UIButton buttonWithType:UIButtonTypeSystem];       // the ball stats on and off, right here
    self.stats.titleLabel.font = OFont(10, UIFontWeightHeavy);
    self.stats.layer.cornerRadius = 9;
    [self.stats addTarget:self action:@selector(statsTapped) forControlEvents:UIControlEventTouchUpInside];
    self.backup = [UIButton buttonWithType:UIButtonTypeSystem];      // the game's left / right hand (BFLeftHand)
    self.backup.titleLabel.font = OFont(10, UIFontWeightHeavy);
    self.backup.layer.cornerRadius = 9;
    [self.backup addTarget:self action:@selector(backupTapped) forControlEvents:UIControlEventTouchUpInside];
    self.reoil = [self quickButton:@selector(reoilTapped)];          // fresh oil now
    self.wipe = [self quickButton:@selector(wipeTapped)];            // wipe the ball (and how oily it is)
    self.pins = [self quickButton:@selector(pinsTapped)];            // pick pins for this shot
    self.racks = [self quickButton:@selector(racksTapped)];          // 2.0.1, at the rack: the rack presets' dial on / off
    [self syncStats];
    self.close = [UIButton buttonWithType:UIButtonTypeSystem];       // "Swipe in from the right": put it away
    [self.close setTitle:@"\u203A\u203A" forState:UIControlStateNormal];
    self.close.titleLabel.font = OFont(17, UIFontWeightHeavy);
    [self.close setTitleColor:ODim(0.55) forState:UIControlStateNormal];
    [self.close addTarget:self action:@selector(swipedAway) forControlEvents:UIControlEventTouchUpInside];
    self.loftTitle = title;
    UIStackView *col = OStack(@[self.close, title, self.value, self.slider, self.stats, self.backup, self.reoil, self.wipe, self.pins, self.racks], UILayoutConstraintAxisVertical, 3);
    col.translatesAutoresizingMaskIntoConstraints = NO;
    [box addSubview:col];
    [NSLayoutConstraint activateConstraints:@[
        [box.widthAnchor constraintEqualToConstant:58],
        [self.slider.heightAnchor constraintEqualToConstant:170],
        [self.stats.heightAnchor constraintEqualToConstant:26],
        [self.backup.heightAnchor constraintEqualToConstant:26],
        [self.reoil.heightAnchor constraintEqualToConstant:26],
        [self.wipe.heightAnchor constraintEqualToConstant:26],
        [self.pins.heightAnchor constraintEqualToConstant:26],
        [self.racks.heightAnchor constraintEqualToConstant:30],
        [col.topAnchor constraintEqualToAnchor:box.topAnchor constant:8],
        [col.bottomAnchor constraintEqualToAnchor:box.bottomAnchor constant:-4],
        [col.leadingAnchor constraintEqualToAnchor:box.leadingAnchor constant:2],
        [col.trailingAnchor constraintEqualToAnchor:box.trailingAnchor constant:-2],
    ]];
    NSLayoutConstraint *ch = [self.close.heightAnchor constraintEqualToConstant:22];
    ch.priority = 999;                                 // gives way to the stack view when the button is hidden
    ch.active = YES;
    self.box = box;
    // "Swipe in from the right": drag it back to the right to put it away. Only a drag that starts out sideways and to
    // the right takes over (the slider's up-and-down drags don't), and a slider move it interrupted is undone.
    UIPanGestureRecognizer *away = [[UIPanGestureRecognizer alloc] initWithTarget:self action:@selector(boxPan:)];
    away.delegate = self;
    [box addGestureRecognizer:away];
    // the grip: a strip at the right edge, as tall as the panel, with a little pill; swipe in from it (or tap it)
    UIView *handle = [UIView new];
    handle.translatesAutoresizingMaskIntoConstraints = NO;
    handle.backgroundColor = [UIColor colorWithWhite:0 alpha:0.011];   // clear, but still takes the touch
    UIView *pill = [UIView new];
    pill.translatesAutoresizingMaskIntoConstraints = NO;
    pill.backgroundColor = [UIColor colorWithWhite:1 alpha:0.45];
    pill.layer.cornerRadius = 2.5;
    pill.userInteractionEnabled = NO;
    [handle addSubview:pill];
    [NSLayoutConstraint activateConstraints:@[
        [handle.widthAnchor constraintEqualToConstant:24],
        [handle.heightAnchor constraintEqualToConstant:230],
        [pill.widthAnchor constraintEqualToConstant:5],
        [pill.heightAnchor constraintEqualToConstant:46],
        [pill.centerYAnchor constraintEqualToAnchor:handle.centerYAnchor],
        [pill.trailingAnchor constraintEqualToAnchor:handle.trailingAnchor constant:-4],
    ]];
    [handle addGestureRecognizer:[[UIPanGestureRecognizer alloc] initWithTarget:self action:@selector(handlePan:)]];
    [handle addGestureRecognizer:[[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(reveal)]];
    self.handle = handle;
}
- (void)handlePan:(UIPanGestureRecognizer *)g {
    if (g.state == UIGestureRecognizerStateChanged && [g translationInView:g.view].x < -20) [self reveal];
}
- (void)reveal {
    if (self.out) return;
    self.out = YES;
    self.fingerDown = NO; self.fingerUpAt = 0;
    [self tick];
    self.box.transform = CGAffineTransformMakeTranslation(80, 0);
    [UIView animateWithDuration:0.18 animations:^{ self.box.transform = CGAffineTransformIdentity; }];
}
- (BOOL)gestureRecognizerShouldBegin:(UIGestureRecognizer *)g {
    if (![g isKindOfClass:[UIPanGestureRecognizer class]] || g.view != self.box) return YES;
    if (!gBF.loftSwipe) return NO;
    CGPoint v = [(UIPanGestureRecognizer *)g velocityInView:g.view], t = [(UIPanGestureRecognizer *)g translationInView:g.view];
    CGFloat dx = fabs(v.x) > 1 ? v.x : t.x, dy = fabs(v.x) > 1 ? v.y : t.y;
    return dx > 0 && dx > 1.3 * fabs(dy);
}
- (void)boxPan:(UIPanGestureRecognizer *)g {
    CGFloat tx = [g translationInView:self.box.superview].x;
    if (g.state == UIGestureRecognizerStateBegan) {
        if (CACurrentMediaTime() - self.slider.beganAt < 1.5 && fabsf(self.slider.value - self.slider.startValue) > 0.01f) {
            self.slider.value = self.slider.startValue;  // the drag began on the slider: put the loft back
            gBF.loftFt = self.slider.value;
            self.value.text = LoftText(gBF.loftFt);
            [self.slider setNeedsDisplay];
            BFSaveConfig();
        }
    } else if (g.state == UIGestureRecognizerStateChanged) {
        self.box.transform = CGAffineTransformMakeTranslation(fmax(0, tx), 0);
    } else if (g.state == UIGestureRecognizerStateEnded || g.state == UIGestureRecognizerStateCancelled) {
        if (g.state == UIGestureRecognizerStateEnded && (tx > 36 || [g velocityInView:self.box].x > 300)) [self swipedAway];
        else [UIView animateWithDuration:0.15 animations:^{ self.box.transform = CGAffineTransformIdentity; }];
    }
}
- (void)swipedAway {
    if (!gBF.loftSwipe) return;
    [UIView animateWithDuration:0.16 animations:^{ self.box.transform = CGAffineTransformMakeTranslation(90, 0); } completion:^(BOOL f) {
        self.out = NO;
        self.box.transform = CGAffineTransformIdentity;
        [self tick];
    }];
}
- (void)syncStats {
    [self.stats setTitle:gBF.hideBallStats ? @"STATS\nOFF" : @"STATS\nON" forState:UIControlStateNormal];
    self.stats.titleLabel.numberOfLines = 2;
    self.stats.titleLabel.textAlignment = NSTextAlignmentCenter;
    [self.stats setTitleColor:gBF.hideBallStats ? ODim(0.6) : [UIColor colorWithWhite:0.08 alpha:1] forState:UIControlStateNormal];
    self.stats.backgroundColor = gBF.hideBallStats ? ODim(0.10) : OYellow();
    int hand = BFLeftHand();
    [self.backup setTitle:hand == 1 ? @"HAND\nLEFT" : hand == 0 ? @"HAND\nRIGHT" : @"HAND\n-" forState:UIControlStateNormal];
    self.backup.titleLabel.numberOfLines = 2;
    self.backup.titleLabel.textAlignment = NSTextAlignmentCenter;
    [self.backup setTitleColor:hand == 1 ? [UIColor colorWithWhite:0.08 alpha:1] : ODim(0.6) forState:UIControlStateNormal];
    self.backup.backgroundColor = hand == 1 ? OYellow() : ODim(0.10);
}
- (UIButton *)quickButton:(SEL)action {
    UIButton *b = [UIButton buttonWithType:UIButtonTypeSystem];
    b.titleLabel.font = OFont(10, UIFontWeightHeavy);
    b.titleLabel.numberOfLines = 2;
    b.titleLabel.textAlignment = NSTextAlignmentCenter;
    b.layer.cornerRadius = 9;
    b.backgroundColor = ODim(0.14);
    [b setTitleColor:UIColor.whiteColor forState:UIControlStateNormal];
    [b addTarget:self action:action forControlEvents:UIControlEventTouchUpInside];
    return b;
}
// The action buttons' labels: Re-oil says DONE for a moment, Wipe shows how oily the ball is.
- (void)syncActions {
    BOOL done = CACurrentMediaTime() - self.reoilAt < 1.2;
    [self.reoil setTitle:done ? @"DONE" : @"RE-OIL" forState:UIControlStateNormal];
    self.reoil.backgroundColor = done ? OYellow() : ODim(0.14);
    [self.reoil setTitleColor:done ? [UIColor colorWithWhite:0.08 alpha:1] : UIColor.whiteColor forState:UIControlStateNormal];
    int pct = (int)lroundf(BFOilBallLevel() * 100);
    [self.wipe setTitle:[NSString stringWithFormat:@"WIPE\n%d%%", pct] forState:UIControlStateNormal];
    [self.wipe setTitleColor:pct > 0 ? UIColor.whiteColor : ODim(0.55) forState:UIControlStateNormal];
    [self.pins setTitle:@"PINS" forState:UIControlStateNormal];
    BOOL dial = gBF.rackDial;                          // the rack presets' dial: on (yellow) or off
    [self.racks setTitle:dial ? @"RACKS\nON" : @"RACKS\nOFF" forState:UIControlStateNormal];
    self.racks.backgroundColor = dial ? OYellow() : ODim(0.14);
    [self.racks setTitleColor:dial ? [UIColor colorWithWhite:0.08 alpha:1] : UIColor.whiteColor forState:UIControlStateNormal];
}
- (void)reoilTapped { BFReoilNow(); self.reoilAt = CACurrentMediaTime(); [self syncActions]; }
- (void)wipeTapped { BFWipeBall(); [self syncActions]; }
- (void)pinsTapped { BFMenuShowPinPickerOneShot(BFStandingMask()); [self tick]; }
- (void)racksTapped { BFRackDialToggle(); [self syncActions]; }
- (void)statsTapped { gBF.hideBallStats = !gBF.hideBallStats; BFSaveConfig(); [self syncStats]; }
- (void)backupTapped { int h = BFLeftHand(); if (h >= 0) BFRequestLeftHand(h == 1 ? 0 : 1); [self syncStats]; }   // the game's own setting
- (void)tick {
    UIWindow *w = OHostWindow();
    int items = BPQuickShown(gBF.quickItems, gBF.oilReal);
    BOOL atRack = gBF.loftHud && BFRackBarVisible();   // 2.0.1: at the rack, only RACKS (the presets' dial on / off)
    if (atRack) items = 0;
    BOOL show = w && ((items && BFLoftHudVisible()) || atRack) && !BFMenuVisible() && !BFMenuPickerVisible() && ![BFOilLibrary shared].showing && !sEditor && ![BFModeSheet shared].showing;
    if (!show) { [self.box removeFromSuperview]; [self.handle removeFromSuperview]; self.out = NO; return; }
    if (!self.box) [self build];
    if (self.watch.view != w) {                     // watch the window's touches (see BFTouchWatch)
        [self.watch.view removeGestureRecognizer:self.watch];
        self.watch = [BFTouchWatch new];
        __weak BFLoftHud *weak = self;
        self.watch.down = ^(UITouch *t) {
            BFLoftHud *me = weak;
            if (!(me.box.superview && !me.box.hidden && [me.box pointInside:[t locationInView:me.box] withEvent:nil]))
                { CGPoint p = [t locationInView:t.window]; BFRackDialTouch(p.x, p.y); }   // the rack dial goes at once too (not for the bar's own buttons)
            BOOL boxUp = me.box.superview && !me.box.hidden, gripUp = me.handle.superview && !me.handle.hidden;
            if (!boxUp && !gripUp) return;
            if (boxUp && [me.box pointInside:[t locationInView:me.box] withEvent:nil]) return;   // on the panel itself
            if (gripUp && [me.handle pointInside:[t locationInView:me.handle] withEvent:nil]) return;   // on the grip
            me.fingerDown = YES;
            me.box.hidden = YES;                          // at once, like the game's own buttons
            me.handle.hidden = YES;
        };
        self.watch.up = ^{ BFLoftHud *me = weak; BFRackDialTouchUp(); if (me.fingerDown) { me.fingerDown = NO; me.fingerUpAt = CACurrentMediaTime(); } };
        [w addGestureRecognizer:self.watch];
    }
    if (self.box.superview != w) {
        [self.box removeFromSuperview];
        [w addSubview:self.box];
        [NSLayoutConstraint activateConstraints:@[   // the right edge: the left one has the game's blue tab
            [self.box.trailingAnchor constraintEqualToAnchor:w.safeAreaLayoutGuide.trailingAnchor constant:-8],
            [self.box.centerYAnchor constraintEqualToAnchor:w.centerYAnchor constant:-30],
        ]];
        self.slider.value = fmaxf(0, fminf(gBF.loftFt, BF_MAX_LOFT));
        [self.slider setNeedsDisplay];
    }
    BOOL tucked = gBF.loftSwipe && !self.out;
    if (tucked && self.handle.superview != w) {
        [self.handle removeFromSuperview];
        [w addSubview:self.handle];
        [NSLayoutConstraint activateConstraints:@[
            [self.handle.trailingAnchor constraintEqualToAnchor:w.trailingAnchor],
            [self.handle.centerYAnchor constraintEqualToAnchor:w.centerYAnchor constant:-30],
        ]];
    } else if (!tucked && self.handle.superview) [self.handle removeFromSuperview];
    if (!self.slider.touching && fabsf(self.slider.value - gBF.loftFt) > 0.01f) {   // changed in the menu
        self.slider.value = fmaxf(0, fminf(gBF.loftFt, BF_MAX_LOFT));
        [self.slider setNeedsDisplay];
    }
    self.value.text = LoftText(gBF.loftFt);
    [self syncStats];
    [self syncActions];
    BOOL loft = (items & BP_QB_LOFT) != 0;             // each part only when it's chosen (and can show)
    self.loftTitle.hidden = !loft; self.value.hidden = !loft; self.slider.hidden = !loft;
    self.stats.hidden = !(items & BP_QB_STATS);
    self.backup.hidden = !(items & BP_QB_BACKUP);
    self.reoil.hidden = !(items & BP_QB_REOIL);
    self.wipe.hidden = !(items & BP_QB_WIPE);
    self.pins.hidden = !(items & BP_QB_PINS);
    self.racks.hidden = !atRack;
    self.close.hidden = !gBF.loftSwipe;
    // hidden while a finger is down on the game (a throw's swipe) and for a moment after: if it was a throw, the game
    // has left "holding the ball" by then and the panel stays away; if it was a tap, it comes back
    BOOL away = self.fingerDown || CACurrentMediaTime() - self.fingerUpAt < 0.4;
    self.box.hidden = away || tucked;
    self.handle.hidden = away;
    [w bringSubviewToFront:self.box];
    if (self.handle.superview) [w bringSubviewToFront:self.handle];
}
@end

static BFOilTab *sTab;
static BFLoftHud *sLoftHud;

static void PinImageUpgrade(void);
static void PinLibMigrate(void);

void BFOilUIStart(void) {
    if (sTab) return;
    ApplyActive();                                 // the pattern you had on last time
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(2 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{ PinImageUpgrade(); PinLibMigrate(); });
    sTab = [BFOilTab new];
    sTab.timer = [NSTimer scheduledTimerWithTimeInterval:0.5 target:sTab selector:@selector(tick) userInfo:nil repeats:YES];
    sLoftHud = [BFLoftHud new];
    sLoftHud.timer = [NSTimer scheduledTimerWithTimeInterval:0.25 target:sLoftHud selector:@selector(tick) userInfo:nil repeats:YES];
    BFRackDialStart();                             // (2.0.1: the rack presets' bar and dial)
}

void BFOilShowLibrary(void) { [[BFOilLibrary shared] show]; }

#pragma mark - oil color picker

// What oil of this hue looks like on the lane: the shader blends wood with the color (about 40% for
// normal oil) and only uses the hue.
static UIColor *OilOnWood(CGFloat hue) {
    CGFloat r, g, b;
    [[UIColor colorWithHue:hue saturation:1 brightness:1 alpha:1] getRed:&r green:&g blue:&b alpha:NULL];
    CGFloat wood[3] = { 0.86, 0.70, 0.50 }, c[3] = { r, g, b };
    for (int i = 0; i < 3; i++) c[i] = wood[i] * (1 + 0.45 * (c[i] - 1));
    return [UIColor colorWithRed:c[0] green:c[1] blue:c[2] alpha:1];
}

static UIImage *RainbowTrack(void) {
    CGSize sz = CGSizeMake(240, 8);
    return [[[UIGraphicsImageRenderer alloc] initWithSize:sz] imageWithActions:^(UIGraphicsImageRendererContext *ctx) {
        for (int x = 0; x < (int)sz.width; x++) {
            [[UIColor colorWithHue:x / sz.width saturation:1 brightness:1 alpha:1] setFill];
            UIRectFill(CGRectMake(x, 0, 1, sz.height));
        }
    }];
}

void BFOilShowColorPicker(void) {
    UIView *overlay, *card;
    UIStackView *stack = OSheet(&overlay, &card, NO);
    if (!overlay) return;
    __weak UIView *weakOverlay = overlay;
    [stack addArrangedSubview:OLabel(@"Oil color", 20, UIFontWeightHeavy, UIColor.whiteColor)];
    [stack addArrangedSubview:OLabel(@"The color the lane shows oil in. Thicker oil is a bit darker, like in the game.", 12, UIFontWeightRegular, ODim(0.55))];

    UILabel *preview = OLabel(@"", 13, UIFontWeightBold, [UIColor colorWithWhite:0.15 alpha:1]);
    preview.textAlignment = NSTextAlignmentCenter;
    preview.layer.cornerRadius = 12;
    preview.clipsToBounds = YES;
    [preview.heightAnchor constraintEqualToConstant:54].active = YES;
    [stack addArrangedSubview:preview];

    UISlider *slider = [UISlider new];
    UIImage *track = [RainbowTrack() resizableImageWithCapInsets:UIEdgeInsetsZero resizingMode:UIImageResizingModeStretch];
    [slider setMinimumTrackImage:track forState:UIControlStateNormal];
    [slider setMaximumTrackImage:track forState:UIControlStateNormal];
    slider.minimumValue = 0;
    slider.maximumValue = 0.999f;
    [stack addArrangedSubview:slider];

    void (^show)(void) = ^{
        BOOL game = gBF.oilHue < 0;
        preview.backgroundColor = game ? [UIColor colorWithRed:0.86 green:0.70 blue:0.50 alpha:1] : OilOnWood(gBF.oilHue);
        preview.text = game ? @"The game's own color" : @"Oil on the lane";
        if (!game) slider.value = gBF.oilHue;
    };
    void (^pick)(CGFloat) = ^(CGFloat hue) {
        gBF.oilHue = hue;
        BFSaveConfig();
        BFOilApplyHue();
        show();
    };
    [slider addAction:[UIAction actionWithHandler:^(UIAction *a) { pick(slider.value); }] forControlEvents:UIControlEventValueChanged];

    NSMutableArray *dots = [NSMutableArray array];
    for (NSNumber *h in @[ @0.0, @0.08, @0.13, @0.33, @0.47, @0.58, @0.75, @0.9 ]) {
        UIButton *b = [UIButton buttonWithType:UIButtonTypeCustom];
        b.backgroundColor = [UIColor colorWithHue:h.doubleValue saturation:0.85 brightness:0.95 alpha:1];
        b.layer.cornerRadius = 15;
        b.layer.borderWidth = 2;
        b.layer.borderColor = ODim(0.25).CGColor;
        [b.widthAnchor constraintEqualToConstant:30].active = YES;
        [b.heightAnchor constraintEqualToConstant:30].active = YES;
        CGFloat hue = h.doubleValue;
        [b addAction:[UIAction actionWithHandler:^(UIAction *a) { pick(hue); }] forControlEvents:UIControlEventTouchUpInside];
        [dots addObject:b];
    }
    UIStackView *row = OStack(dots, UILayoutConstraintAxisHorizontal, 8);
    row.distribution = UIStackViewDistributionEqualSpacing;
    [stack addArrangedSubview:row];

    UIButton *reset = OButton(@"Use the game's color", NO, nil, nil);
    [reset addAction:[UIAction actionWithHandler:^(UIAction *a) {
        gBF.oilHue = -1;
        BFSaveConfig();
        show();
    }] forControlEvents:UIControlEventTouchUpInside];
    UIButton *done = OButton(@"Done", YES, nil, nil);
    [done addAction:[UIAction actionWithHandler:^(UIAction *a) { ODismiss(weakOverlay); }] forControlEvents:UIControlEventTouchUpInside];
    UIStackView *btns = OStack(@[reset, done], UILayoutConstraintAxisHorizontal, 8);
    btns.distribution = UIStackViewDistributionFillEqually;
    [stack addArrangedSubview:btns];
    if (gBF.oilHue < 0) slider.value = 0.4f;
    show();
    OPresent(overlay, card, NO);
}

#pragma mark - Kegel pattern files (.zip from the Kegel Pattern Library, .Pattern, .txt)

// .Pattern: Kegel's JSON (Name, Distance, ReverseDropBrushDistance, Forward/ReverseLoadscreens with
// Start, Stop, Loads, SpeedIps, EndDistance, Microliter). Exact distances.
static NSDictionary *KegelFromJSON(NSData *data) {
    if (data.length >= 3 && ((const uint8_t *)data.bytes)[0] == 0xEF) data = [data subdataWithRange:NSMakeRange(3, data.length - 3)];
    NSDictionary *j = [NSJSONSerialization JSONObjectWithData:data options:0 error:nil];
    if (![j isKindOfClass:[NSDictionary class]] || ![j[@"ForwardLoadscreens"] isKindOfClass:[NSArray class]]) return nil;
    NSMutableArray *fr[2] = { [NSMutableArray array], [NSMutableArray array] };
    int ul = 50;
    NSArray *src[2] = { j[@"ForwardLoadscreens"], j[@"ReverseLoadscreens"] };
    for (int d = 0; d < 2; d++) {
        if (![src[d] isKindOfClass:[NSArray class]]) continue;
        for (NSDictionary *s in src[d]) {
            if (![s isKindOfClass:[NSDictionary class]] || [s[@"SpeedIps"] intValue] <= 0 || [s[@"Stop"] intValue] <= 0) continue;
            if ([s[@"Microliter"] intValue] > 0) ul = [s[@"Microliter"] intValue];
            [fr[d] addObject:@[ @([s[@"Start"] intValue]), @([s[@"Stop"] intValue]), @([s[@"Loads"] intValue]),
                                @([s[@"SpeedIps"] intValue]), @([s[@"EndDistance"] floatValue]), @([s[@"Microliter"] intValue] ?: 50) ]];
        }
    }
    if (!fr[0].count) return nil;
    NSString *name = [j[@"Name"] isKindOfClass:[NSString class]] ? j[@"Name"] : @"Kegel pattern";
    return @{ @"name": name, @"feet": @([j[@"Distance"] intValue]), @"drop": @([j[@"ReverseDropBrushDistance"] intValue]),
              @"ul": @(ul), @"fwd": fr[0], @"rev": fr[1], @"precise": @YES };
}

// .txt: the Kegel text export, the same format as the game's 48 built-in patterns (shared parser,
// KegelParse.h). Distances in these files are cut to one decimal, so they are recomputed from the loads.
static NSDictionary *KegelFromText(NSString *text) {
    std::vector<std::string> lines;
    for (NSString *l in [[text stringByReplacingOccurrencesOfString:@"\r" withString:@""] componentsSeparatedByString:@"\n"])
        lines.push_back(l.UTF8String ?: "");
    KegelFile f = KegelParseLines(lines);
    if (!f.ok) return nil;
    NSMutableArray *fr[2] = { [NSMutableArray array], [NSMutableArray array] };
    for (const KegelFileStep &k : f.fwd) [fr[0] addObject:@[ @(k.start), @(k.stop), @(k.loads), @(k.speed), @(k.end), @(f.ul) ]];
    for (const KegelFileStep &k : f.rev) [fr[1] addObject:@[ @(k.start), @(k.stop), @(k.loads), @(k.speed), @(k.end), @(f.ul) ]];
    NSString *name = [NSString stringWithUTF8String:f.name.c_str()];
    if (lines.size() > 2 && KegelTrim(lines[0]) != "-1") {     // the other layout: line 1 is the series, line 2 holds the name
        NSString *l2 = [NSString stringWithUTF8String:lines[2].c_str()] ?: @"";
        NSString *clean = [[l2 stringByReplacingOccurrencesOfString:@"<[^>]*>" withString:@"" options:NSRegularExpressionSearch range:NSMakeRange(0, l2.length)]
                           stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
        if (clean.length) name = clean;
    }
    return @{ @"name": name.length ? name : @"Kegel pattern", @"feet": @(f.feet), @"drop": @(f.drop), @"ul": @(f.ul),
              @"fwd": fr[0], @"rev": fr[1] };
}

// PDF from the Kegel Pattern Library (website / app "download"): the data sheet. Its text has one line
// per step, "# START STOP LOADS MICS SPEED BUFF TANK from -> to T.OIL" (e.g. "2 2L 6R 1 50 14 500 A - 4 →6
// 1,650"), forward rows before "REVERSE LOADS DATA" and reverse rows after it; "37 FEET" (distance) then
// "30 FEET" (drop brush). Distances are whole feet, which is what the engine works in (whole-foot rows).
static int KegelBoard(NSString *t) {               // "2L" -> 2, "6R" -> 34, "20" -> 20
    t = [[t stringByReplacingOccurrencesOfString:@" " withString:@""] uppercaseString];
    int n = t.intValue;
    if ([t hasSuffix:@"R"]) return 40 - n;
    return n;
}

static NSDictionary *KegelFromPDFText(NSString *text, NSString *title) {
    if (!text.length) return nil;
    static NSRegularExpression *row, *feet;
    if (!row) {
        row = [NSRegularExpression regularExpressionWithPattern:
               @"(?<![\\d.,])(\\d{1,2})\\s+(\\d{1,2}\\s?[LR]|20)\\s+(\\d{1,2}\\s?[LR]|20)\\s+(\\d{1,2})\\s+(\\d{1,3})\\s+(\\d{1,2})\\s+(\\d{1,4})"
               @"\\s+(?:[A-Za-z][^\\d]{0,24}?)?\\s*(\\d{1,2}(?:\\.\\d+)?)\\s*(?:\\u2192|->|>|\\u2013|-|to)?\\s*(\\d{1,2}(?:\\.\\d+)?)\\s+[\\d,]+"
                                                       options:NSRegularExpressionCaseInsensitive error:nil];
        feet = [NSRegularExpression regularExpressionWithPattern:@"(\\d{1,2})\\s*FEET" options:NSRegularExpressionCaseInsensitive error:nil];
    }
    NSUInteger revAt = [text rangeOfString:@"REVERSE\\s+LOADS" options:NSCaseInsensitiveSearch | NSRegularExpressionSearch].location;
    NSMutableArray *fr[2] = { [NSMutableArray array], [NSMutableArray array] };
    int ul = 0, lastNum[2] = { 0, 0 };
    for (NSTextCheckingResult *m in [row matchesInString:text options:0 range:NSMakeRange(0, text.length)]) {
        NSString *(^g)(NSUInteger) = ^NSString *(NSUInteger i) { return [text substringWithRange:[m rangeAtIndex:i]]; };
        int num = g(1).intValue;
        int d = (revAt != NSNotFound) ? (m.range.location > revAt ? 1 : 0)
                                      : ((lastNum[1] > 0 || (num == 1 && lastNum[0] > 0)) ? 1 : 0);   // no heading: numbering restarts
        if (num != lastNum[d] + 1) continue;       // rows come numbered 1, 2, 3... in each table
        lastNum[d] = num;
        if (!ul) ul = g(5).intValue;
        [fr[d] addObject:@[ @(KegelBoard(g(2))), @(KegelBoard(g(3))), @(g(4).intValue), @(g(6).intValue), @(g(9).floatValue), @(g(5).intValue) ]];
    }
    if (!fr[0].count) return nil;
    NSArray *ft = [feet matchesInString:text options:0 range:NSMakeRange(0, text.length)];
    int distance = ft.count > 0 ? [text substringWithRange:[ft[0] rangeAtIndex:1]].intValue : 0;
    int drop = ft.count > 1 ? [text substringWithRange:[ft[1] rangeAtIndex:1]].intValue : 0;
    NSRange dl = [text rangeOfString:@"DROP\\s*BRUSH:" options:NSCaseInsensitiveSearch | NSRegularExpressionSearch];
    if (dl.location != NSNotFound) {                // "DROP BRUSH: 30 FEET" when the label sits next to its value
        NSTextCheckingResult *m = [feet firstMatchInString:text options:0 range:NSMakeRange(NSMaxRange(dl), MIN((NSUInteger)24, text.length - NSMaxRange(dl)))];
        if (m) drop = [text substringWithRange:[m rangeAtIndex:1]].intValue;
    }
    return @{ @"name": title.length ? title : @"Kegel pattern", @"feet": @(distance), @"drop": @(drop),
              @"ul": @(ul ?: 50), @"fwd": fr[0], @"rev": fr[1] };
}

static NSDictionary *KegelFromPDF(NSData *data, NSString *fileName) {
    PDFDocument *doc = [[PDFDocument alloc] initWithData:data];
    if (!doc) return nil;
    NSMutableString *text = [NSMutableString string];
    for (NSInteger i = 0; i < doc.pageCount; i++) { NSString *t = [doc pageAtIndex:i].string; if (t) [text appendFormat:@"%@\n", t]; }
    NSString *title = doc.documentAttributes[PDFDocumentTitleAttribute];
    if (![title isKindOfClass:[NSString class]] || !title.length)
        title = [[fileName stringByDeletingPathExtension] stringByReplacingOccurrencesOfString:@"_" withString:@" "];
    return KegelFromPDFText(text, title);
}

// The first file in a .zip whose name ends with ext (skips macOS "__MACOSX" copies). Stored or deflated.
static NSData *ZipFile(NSData *zip, NSString *ext) {
    const uint8_t *b = (const uint8_t *)zip.bytes;
    NSUInteger n = zip.length;
    auto u16 = [&](NSUInteger o) -> uint32_t { return o + 2 <= n ? (uint32_t)(b[o] | b[o + 1] << 8) : 0; };
    auto u32 = [&](NSUInteger o) -> uint32_t { return o + 4 <= n ? (uint32_t)(b[o] | b[o + 1] << 8 | b[o + 2] << 16 | (uint32_t)b[o + 3] << 24) : 0; };
    if (n < 22) return nil;
    NSUInteger eocd = NSNotFound;
    for (NSUInteger o = n - 22; o + 1 > 0 && n - o < 70000; o--) { if (u32(o) == 0x06054b50) { eocd = o; break; } if (o == 0) break; }
    if (eocd == NSNotFound) return nil;
    NSUInteger count = u16(eocd + 10), cd = u32(eocd + 16);
    for (NSUInteger i = 0; i < count && cd + 46 <= n; i++) {
        if (u32(cd) != 0x02014b50) break;
        uint32_t method = u16(cd + 10), csize = u32(cd + 20), usize = u32(cd + 24);
        uint32_t nl = u16(cd + 28), xl = u16(cd + 30), cl = u16(cd + 32), lho = u32(cd + 42);
        NSString *name = cd + 46 + nl <= n ? [[NSString alloc] initWithBytes:b + cd + 46 length:nl encoding:NSUTF8StringEncoding] : nil;
        cd += 46 + nl + xl + cl;
        if (!name || [name hasPrefix:@"__MACOSX"] || ![name.lowercaseString hasSuffix:ext]) continue;
        if (lho + 30 > n || u32(lho) != 0x04034b50) continue;
        NSUInteger data = lho + 30 + u16(lho + 26) + u16(lho + 28);
        if (data + csize > n) continue;
        NSData *raw = [zip subdataWithRange:NSMakeRange(data, csize)];
        if (method == 0) return raw;
        if (method == 8) {                         // raw deflate (Apple's "zlib" algorithm)
            NSData *out = [raw decompressedDataUsingAlgorithm:NSDataCompressionAlgorithmZlib error:nil];
            if (out && (!usize || out.length == usize)) return out;
        }
    }
    return nil;
}

static NSDictionary *KegelImport(NSData *data, NSString *fileName) {
    if (!data.length) return nil;
    const uint8_t *b = (const uint8_t *)data.bytes;
    NSDictionary *k = nil;
    if (data.length > 4 && b[0] == 'P' && b[1] == 'K') {
        NSData *p = ZipFile(data, @".pattern");
        if (p) k = KegelFromJSON(p);
        if (!k) { NSData *t = ZipFile(data, @".txt"); if (t) k = KegelFromText([[NSString alloc] initWithData:t encoding:NSUTF8StringEncoding] ?: [[NSString alloc] initWithData:t encoding:NSISOLatin1StringEncoding]); }
        if (!k) { NSData *pdf = ZipFile(data, @".pdf"); if (pdf) k = KegelFromPDF(pdf, fileName); }
    } else if (data.length > 4 && b[0] == '%' && b[1] == 'P' && b[2] == 'D' && b[3] == 'F') {
        k = KegelFromPDF(data, fileName);
    } else {
        k = KegelFromJSON(data);
        if (!k) k = KegelFromText([[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding] ?: [[NSString alloc] initWithData:data encoding:NSISOLatin1StringEncoding]);
    }
    if (!k) return nil;
    NSMutableDictionary *p = [k mutableCopy];
    p[@"id"] = NSUUID.UUID.UUIDString;
    p[@"fwd"] = CleanSteps(k[@"fwd"]);
    p[@"rev"] = CleanSteps(k[@"rev"]);
    p[@"base"] = @0;
    p[@"exact"] = @YES;                            // the file's own step distances
    p[@"precise"] = k[@"precise"] ?: @NO;          // exact only for the .Pattern file (a PDF / text sheet is rounded to whole feet)
    NSString *name = [k[@"name"] stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
    p[@"name"] = name.length ? [name substringToIndex:MIN((NSUInteger)40, name.length)] : (fileName.stringByDeletingPathExtension ?: @"Kegel pattern");
    return p;
}

@interface BFKegelPicker : NSObject <UIDocumentPickerDelegate>
@property (nonatomic, copy) void (^done)(NSDictionary *pattern, NSString *error);
@end
@implementation BFKegelPicker
- (void)documentPicker:(UIDocumentPickerViewController *)c didPickDocumentsAtURLs:(NSArray<NSURL *> *)urls {
    NSURL *u = urls.firstObject;
    BOOL scoped = [u startAccessingSecurityScopedResource];
    NSData *d = u ? [NSData dataWithContentsOfURL:u] : nil;
    if (scoped) [u stopAccessingSecurityScopedResource];
    NSDictionary *p = KegelImport(d, u.lastPathComponent);
    ODonePresenting();
    if (self.done) self.done(p, p ? nil : @"That file isn't a Kegel pattern (a .pdf, .zip, .Pattern or .txt from the Kegel Pattern Library)");
}
- (void)documentPickerWasCancelled:(UIDocumentPickerViewController *)c { ODonePresenting(); }
@end

static BFKegelPicker *sKegelPicker;

static void ImportKegelFile(void (^done)(NSDictionary *pattern, NSString *error)) {
    UIDocumentPickerViewController *pick = [[UIDocumentPickerViewController alloc] initForOpeningContentTypes:@[ UTTypeItem ] asCopy:YES];
    sKegelPicker = [BFKegelPicker new];
    sKegelPicker.done = done;
    pick.delegate = sKegelPicker;
    pick.allowsMultipleSelection = NO;
    OPresentVC(pick);
}

#pragma mark - your own pin image

#import "PinGuide.h"

#import "PinWrap.h"

static NSString *PinSourcePath(void) {           // the picture as picked, so later fixes can redo it
    return [[NS(BFPinImagePath()) stringByDeletingLastPathComponent] stringByAppendingPathComponent:@"pin_image_source.png"];
}

// Draw a UIImage into a w x h RGBA buffer (rows top-down) on white; transparent parts become pin white.
static uint8_t *PinRGBA(UIImage *img, int w, int h) {
    uint8_t *buf = (uint8_t *)calloc((size_t)w * h, 4);
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGContextRef ctx = buf ? CGBitmapContextCreate(buf, w, h, 8, w * 4, cs, kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big) : NULL;
    CGColorSpaceRelease(cs);
    if (!ctx) { free(buf); return NULL; }
    CGContextSetRGBFillColor(ctx, 1, 1, 1, 1);
    CGContextFillRect(ctx, CGRectMake(0, 0, w, h));
    CGContextTranslateCTM(ctx, 0, h);
    CGContextScaleCTM(ctx, 1, -1);
    UIGraphicsPushContext(ctx);
    if (img) [img drawInRect:CGRectMake(0, 0, w, h)];
    UIGraphicsPopContext();
    CGContextRelease(ctx);
    return buf;
}

static NSData *PinPNG(uint8_t *buf, int side) {
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGContextRef ctx = CGBitmapContextCreate(buf, side, side, 8, side * 4, cs, kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
    CGColorSpaceRelease(cs);
    CGImageRef cg = ctx ? CGBitmapContextCreateImage(ctx) : NULL;
    if (ctx) CGContextRelease(ctx);
    NSData *png = cg ? UIImagePNGRepresentation([UIImage imageWithCGImage:cg]) : nil;
    if (cg) CGImageRelease(cg);
    return png;
}

// Two layouts, told apart by shape:
//  - wrap (about 2:1): the pin's surface unrolled evenly (see the wrap guide); converted to the game's
//    layout from the pin's 3D shape, so the seams always match.
//  - game layout (square): the game's own pin picture; the area around the half-pin shapes is filled from
//    their edges (no crack), including background-colored slivers just inside the edges.
static NSData *PinProcess(UIImage *img, NSString **message) {
    if (message) *message = nil;
    if (!img || img.size.width < 8 || img.size.height < 8) { if (message) *message = @"That picture couldn't be read."; return nil; }
    CGFloat w = img.size.width * img.scale, h = img.size.height * img.scale;
    BOOL wrap = w >= h * 1.5;
    BOOL square = fabs(w - h) < 2;
    int side;
    uint8_t *out;
    if (wrap) {
        int ww = (int)MIN(4096, MAX(512, w)), wh = (int)MIN(2048, MAX(256, h * ww / w));
        side = ww >= 3000 ? 2048 : 1024;
        uint8_t *src = PinRGBA(img, ww, wh);
        uint8_t *tmpl = PinRGBA([UIImage imageWithData:[NSData dataWithBytes:kBPPinTemplatePNG length:kBPPinTemplatePNGLen]], side, side);
        out = (uint8_t *)calloc((size_t)side * side, 4);
        if (src && tmpl && out) PinWrapToLayout(src, ww, wh, tmpl, out, side);
        free(src);
        free(tmpl);
        if (out) PinFillAround(out, side, 0);
    } else {
        side = (int)MIN(2048, MAX(512, MAX(w, h)));
        out = PinRGBA(img, side, side);
        if (out) PinFillAround(out, side, 1);
    }
    if (!out) { if (message) *message = @"Couldn't read that picture."; return nil; }
    NSData *png = PinPNG(out, side);
    free(out);
    if (!png) { if (message) *message = @"Couldn't read that picture."; return nil; }
    if (message) *message = wrap ? [NSString stringWithFormat:@"Wrap picture (%d px). Seams always match in this layout.", side]
                          : square ? [NSString stringWithFormat:@"Pin picture (%d px).", side]
                                   : [NSString stringWithFormat:@"It wasn't square or 2:1, so it was stretched to %d x %d (game layout).", side, side];
    return png;
}

// The old single-picture save (still used once, to redo a pre-1.4.8 picture from its original).
static NSString *SavePinImage(UIImage *img, BOOL turnOn) {
    NSString *msg;
    NSData *png = PinProcess(img, &msg);
    if (!png) return msg;
    NSString *path = NS(BFPinImagePath());
    [[NSFileManager defaultManager] createDirectoryAtPath:path.stringByDeletingLastPathComponent withIntermediateDirectories:YES attributes:nil error:nil];
    if (![png writeToFile:path atomically:YES]) return @"Couldn't save the picture.";
    if (turnOn) {
        [UIImagePNGRepresentation(img) writeToFile:PinSourcePath() atomically:YES];
        gBF.pinImage = YES;
        BFSaveConfig();
    }
    return msg;
}

static void PinAddPicked(UIImage *img, void (^done)(NSString *message));   // the pin library (below)

@interface BFPinPicker : NSObject <PHPickerViewControllerDelegate, UIDocumentPickerDelegate>
@property (nonatomic, copy) void (^done)(NSString *message);
@property (nonatomic, copy) void (^onImage)(UIImage *img);   // set: the picture goes here (the alley background) instead
@end
@implementation BFPinPicker
- (void)finish:(UIImage *)img {
    if (!img) return;
    if (self.onImage) { void (^cb)(UIImage *) = self.onImage; dispatch_async(dispatch_get_main_queue(), ^{ cb(img); }); return; }
    PinAddPicked(img, self.done);                // into the pin library, and on the pins
}
- (void)picker:(PHPickerViewController *)picker didFinishPicking:(NSArray<PHPickerResult *> *)results {
    [picker dismissViewControllerAnimated:YES completion:^{ ODonePresenting(); }];
    NSItemProvider *ip = results.firstObject.itemProvider;
    if (![ip canLoadObjectOfClass:[UIImage class]]) return;
    [ip loadObjectOfClass:[UIImage class] completionHandler:^(id<NSItemProviderReading> obj, NSError *e) {
        [self finish:[obj isKindOfClass:[UIImage class]] ? (UIImage *)obj : nil];
    }];
}
- (void)documentPicker:(UIDocumentPickerViewController *)c didPickDocumentsAtURLs:(NSArray<NSURL *> *)urls {
    NSURL *u = urls.firstObject;
    BOOL scoped = [u startAccessingSecurityScopedResource];
    NSData *d = u ? [NSData dataWithContentsOfURL:u] : nil;
    if (scoped) [u stopAccessingSecurityScopedResource];
    ODonePresenting();
    UIImage *img = d ? [UIImage imageWithData:d] : nil;
    if (!img && self.done) { self.done(@"That file isn't a picture (use PNG or JPEG)."); return; }
    [self finish:img];
}
- (void)documentPickerWasCancelled:(UIDocumentPickerViewController *)c { ODonePresenting(); }
@end

static BFPinPicker *sPinPicker;

// When a version improves the processing, redo the saved picture from the original (kept since 1.4.8).
static void PinImageUpgrade(void) {
    NSString *key = @"BowlingPlus.pinImageV148";
    if ([[NSUserDefaults standardUserDefaults] boolForKey:key]) return;
    [[NSUserDefaults standardUserDefaults] setBool:YES forKey:key];
    UIImage *img = [UIImage imageWithContentsOfFile:PinSourcePath()];
    if (img) BFLog(@"pin image: %@", SavePinImage(img, NO));
}

static void PickPicture(BOOL fromFiles, void (^done)(NSString *message), void (^onImage)(UIImage *));
void BFPinImagePick(BOOL fromFiles, void (^done)(NSString *message)) { PickPicture(fromFiles, done, nil); }
void BFPictureImagePick(void (^done)(NSString *message), void (^onImage)(UIImage *)) { PickPicture(NO, done, onImage); }   // a photo, handed back as is
static void PickPicture(BOOL fromFiles, void (^done)(NSString *message), void (^onImage)(UIImage *)) {
    sPinPicker = [BFPinPicker new];
    sPinPicker.done = done;
    sPinPicker.onImage = onImage;
    if (fromFiles) {
        UIDocumentPickerViewController *pick = [[UIDocumentPickerViewController alloc] initForOpeningContentTypes:@[ UTTypeImage ] asCopy:YES];
        pick.delegate = sPinPicker;
        OPresentVC(pick);
    } else {
        PHPickerConfiguration *cfg = [PHPickerConfiguration new];
        cfg.filter = [PHPickerFilter imagesFilter];
        cfg.selectionLimit = 1;
        PHPickerViewController *pick = [[PHPickerViewController alloc] initWithConfiguration:cfg];
        pick.delegate = sPinPicker;
        OPresentVC(pick);
    }
}

// The layout guide and a clean template (the game's own pin, 1024 x 1024), as files to save or send.
void BFPinImageShareGuide(void) {
    NSString *dir = [NSTemporaryDirectory() stringByAppendingPathComponent:@"BowlingPlus"];
    [[NSFileManager defaultManager] createDirectoryAtPath:dir withIntermediateDirectories:YES attributes:nil error:nil];
    NSString *wguide = [dir stringByAppendingPathComponent:@"BowlingPlus pin wrap guide.png"];
    NSString *wtmpl = [dir stringByAppendingPathComponent:@"BowlingPlus pin wrap template 2048x1024.png"];
    NSString *guide = [dir stringByAppendingPathComponent:@"BowlingPlus pin layout guide (game layout).png"];
    NSString *tmpl = [dir stringByAppendingPathComponent:@"BowlingPlus pin template (game layout).png"];
    [[NSData dataWithBytes:kBPPinWrapGuidePNG length:kBPPinWrapGuidePNGLen] writeToFile:wguide atomically:YES];
    [[NSData dataWithBytes:kBPPinWrapTemplatePNG length:kBPPinWrapTemplatePNGLen] writeToFile:wtmpl atomically:YES];
    [[NSData dataWithBytes:kBPPinGuidePNG length:kBPPinGuidePNGLen] writeToFile:guide atomically:YES];
    [[NSData dataWithBytes:kBPPinTemplatePNG length:kBPPinTemplatePNGLen] writeToFile:tmpl atomically:YES];
    // The wrap sheet is the way to design a pin (one piece, no seams). The game-layout files stay on GitHub
    // (pins/) for anyone who wants them; square pictures in that layout still work.
    (void)guide; (void)tmpl;
    UIActivityViewController *avc = [[UIActivityViewController alloc] initWithActivityItems:@[ [NSURL fileURLWithPath:wguide], [NSURL fileURLWithPath:wtmpl] ]
                                                                      applicationActivities:nil];
    avc.completionWithItemsHandler = ^(UIActivityType t, BOOL done, NSArray *r, NSError *e) { ODonePresenting(); };
    OPresentVC(avc);
}

#pragma mark - pin library (1.6.8)

// Your pin pictures and the built-in ones (PinPresets.h), each kept in the game's layout under
// Documents/BowlingPlus/pins/<id>.png (and the picture as picked, <id>_src.png). Choosing one copies it to
// pin_image.png, the file the game side (Game.mm, PinImageTick) watches; nothing else changes there.
// The switch in the menu (gBF.pinImage) still turns custom pins on and off; the last one chosen is kept.

#include "PinPresets.h"
#include "PinPreview.h"

static NSString *const kPinLibKey = @"BowlingPlus.pinLibrary";   // [{id, name}]: your own pictures, newest last
static NSString *const kPinLastKey = @"BowlingPlus.pinActive";   // the last one chosen

static NSString *PinLibDir(void) { return [[NS(BFPinImagePath()) stringByDeletingLastPathComponent] stringByAppendingPathComponent:@"pins"]; }
static NSString *PinFile(NSString *pid) { return [PinLibDir() stringByAppendingPathComponent:[pid stringByAppendingString:@".png"]]; }
static NSString *PinSrcFile(NSString *pid) { return [PinLibDir() stringByAppendingPathComponent:[pid stringByAppendingString:@"_src.png"]]; }

static NSMutableArray<NSDictionary *> *PinLibLoad(void) {
    NSMutableArray *out = [NSMutableArray array];
    for (id e in MirroredArray(kPinLibKey, nil, @"pin_library.json"))
        if ([e isKindOfClass:[NSDictionary class]] && [e[@"id"] isKindOfClass:[NSString class]]) [out addObject:e];
    return out;
}
static void PinLibSave(NSArray *a) {
    [[NSUserDefaults standardUserDefaults] setObject:a forKey:kPinLibKey];
    BFWriteJsonFile(@"pin_library.json", a);
}
static NSString *PinLastId(void) { return [[NSUserDefaults standardUserDefaults] stringForKey:kPinLastKey]; }
static void PinSetLastId(NSString *pid) { [[NSUserDefaults standardUserDefaults] setObject:pid forKey:kPinLastKey]; }

static const BPPinPreset *PinPresetFor(NSString *pid) {
    for (int i = 0; i < kBPPinPresetCount; i++)
        if ([pid isEqualToString:[@"preset." stringByAppendingString:@(kBPPinPresets[i].id)]]) return &kBPPinPresets[i];
    return NULL;
}
static NSDictionary *PinEntry(NSString *pid) {
    if (!pid.length) return nil;
    const BPPinPreset *p = PinPresetFor(pid);
    if (p) return @{ @"id": pid, @"name": @(p->name), @"sub": @(p->sub), @"preset": @YES };
    for (NSDictionary *e in PinLibLoad()) if ([e[@"id"] isEqualToString:pid]) return e;
    return nil;
}
static NSString *PinActiveId(void) { return gBF.pinImage && PinEntry(PinLastId()) ? PinLastId() : nil; }

// The entry's picture in the game's layout; a preset is converted on first use (a second or two: call it off the
// main thread). nil if it can't be made.
static NSString *PinEnsureFile(NSString *pid) {
    NSString *f = PinFile(pid);
    if ([[NSFileManager defaultManager] fileExistsAtPath:f]) return f;
    const BPPinPreset *p = PinPresetFor(pid);
    if (!p) return nil;
    UIImage *img = [UIImage imageWithData:[NSData dataWithBytesNoCopy:(void *)p->png length:p->len freeWhenDone:NO]];
    NSData *png = PinProcess(img, NULL);
    if (!png) return nil;
    [[NSFileManager defaultManager] createDirectoryAtPath:PinLibDir() withIntermediateDirectories:YES attributes:nil error:nil];
    return [png writeToFile:f atomically:YES] ? f : nil;
}

// Puts an entry on the pins (nil: the game's own pins). Returns a line for the user.
static NSString *PinUse(NSString *pid) {
    if (!pid) {
        gBF.pinImage = NO;
        BFSaveConfig();
        return @"The game's own pins.";
    }
    NSString *f = PinEnsureFile(pid);
    NSData *d = f ? [NSData dataWithContentsOfFile:f] : nil;
    if (!d.length) return @"Couldn't read that pin picture.";
    NSString *path = NS(BFPinImagePath());
    [[NSFileManager defaultManager] createDirectoryAtPath:path.stringByDeletingLastPathComponent withIntermediateDirectories:YES attributes:nil error:nil];
    if (![d writeToFile:path atomically:YES]) return @"Couldn't save the pin picture.";
    PinSetLastId(pid);
    gBF.pinImage = YES;
    BFSaveConfig();
    return [NSString stringWithFormat:@"On the pins: %@", PinEntry(pid)[@"name"] ?: @"your picture"];
}

// 1.6.8: the picture you had becomes the first entry of the library ("My pin").
static void PinLibMigrate(void) {
    NSString *key = @"BowlingPlus.pinLibraryV1";
    if ([[NSUserDefaults standardUserDefaults] boolForKey:key]) return;
    [[NSUserDefaults standardUserDefaults] setBool:YES forKey:key];
    NSFileManager *fm = [NSFileManager defaultManager];
    if (![fm fileExistsAtPath:NS(BFPinImagePath())]) return;
    NSString *pid = [@"my." stringByAppendingString:NSUUID.UUID.UUIDString];
    [fm createDirectoryAtPath:PinLibDir() withIntermediateDirectories:YES attributes:nil error:nil];
    if (![fm copyItemAtPath:NS(BFPinImagePath()) toPath:PinFile(pid) error:nil]) return;
    [fm copyItemAtPath:PinSourcePath() toPath:PinSrcFile(pid) error:nil];
    NSMutableArray *lib = PinLibLoad();
    [lib addObject:@{ @"id": pid, @"name": @"My pin" }];
    PinLibSave(lib);
    PinSetLastId(pid);
    BFLog(@"pin library: your pin picture is now \"My pin\"");
}

static void PinAddPicked(UIImage *img, void (^done)(NSString *message)) {     // (any thread)
    NSString *msg;
    NSData *png = PinProcess(img, &msg);
    if (!png) { dispatch_async(dispatch_get_main_queue(), ^{ if (done) done(msg); }); return; }
    NSString *pid = [@"my." stringByAppendingString:NSUUID.UUID.UUIDString];
    [[NSFileManager defaultManager] createDirectoryAtPath:PinLibDir() withIntermediateDirectories:YES attributes:nil error:nil];
    BOOL ok = [png writeToFile:PinFile(pid) atomically:YES];
    if (ok) [UIImagePNGRepresentation(img) writeToFile:PinSrcFile(pid) atomically:YES];
    dispatch_async(dispatch_get_main_queue(), ^{
        if (!ok) { if (done) done(@"Couldn't save the picture."); return; }
        NSMutableArray *lib = PinLibLoad();
        [lib addObject:@{ @"id": pid, @"name": [NSString stringWithFormat:@"My pin %lu", (unsigned long)lib.count + 1] }];
        PinLibSave(lib);
        NSString *used = PinUse(pid);
        [[NSNotificationCenter defaultCenter] postNotificationName:@"BFPinLibraryChanged" object:pid];
        if (done) done([NSString stringWithFormat:@"%@ %@", used, msg ?: @""]);
    });
}

NSString *BFPinActiveName(void) { return PinEntry(PinActiveId())[@"name"]; }
NSString *BFPinUseLast(void) { return PinUse(PinEntry(PinLastId()) ? PinLastId() : nil); }

#pragma mark - the spinning preview

// Renders the pin (PinPreview.h) on a background queue, 30 times a second while it's on screen. Drag to turn it.
@interface BFPinSpin : UIView
@property (nonatomic, strong) UIImageView *imageView;
@property (nonatomic, strong) UILabel *note;
@property (nonatomic, strong) CADisplayLink *link;
@property (nonatomic) dispatch_queue_t queue;
@property (nonatomic) CFTimeInterval lastTime, holdUntil;
@property (atomic) float angle;
@property (atomic) BOOL busy;
@property (atomic) uint8_t *tex;           // side x side RGBA (owned; swapped on the queue)
@property (atomic) int side;
@property (nonatomic) int texGen;
- (void)showFile:(NSString *)file orPNG:(NSData *)png;
- (void)stop;
@end

@implementation BFPinSpin {
    BPPinShade _shade;
    std::vector<uint8_t> _out;
    std::vector<float> _z;
}
- (instancetype)init {
    if ((self = [super initWithFrame:CGRectZero])) {
        self.queue = dispatch_queue_create("bowlingplus.pinspin", DISPATCH_QUEUE_SERIAL);
        self.imageView = [UIImageView new];
        self.imageView.contentMode = UIViewContentModeScaleAspectFit;
        self.imageView.translatesAutoresizingMaskIntoConstraints = NO;
        [self addSubview:self.imageView];
        self.note = OLabel(@"", 12, UIFontWeightSemibold, ODim(0.6));
        self.note.textAlignment = NSTextAlignmentCenter;
        self.note.translatesAutoresizingMaskIntoConstraints = NO;
        [self addSubview:self.note];
        [NSLayoutConstraint activateConstraints:@[
            [self.imageView.topAnchor constraintEqualToAnchor:self.topAnchor],
            [self.imageView.bottomAnchor constraintEqualToAnchor:self.bottomAnchor],
            [self.imageView.leadingAnchor constraintEqualToAnchor:self.leadingAnchor],
            [self.imageView.trailingAnchor constraintEqualToAnchor:self.trailingAnchor],
            [self.note.centerXAnchor constraintEqualToAnchor:self.centerXAnchor],
            [self.note.centerYAnchor constraintEqualToAnchor:self.centerYAnchor],
        ]];
        UIPanGestureRecognizer *pan = [[UIPanGestureRecognizer alloc] initWithTarget:self action:@selector(pan:)];
        [self addGestureRecognizer:pan];
        self.angle = -0.6f;                              // start a little turned, so it doesn't look flat
        self.link = [CADisplayLink displayLinkWithTarget:self selector:@selector(frame:)];
        self.link.preferredFramesPerSecond = 30;
        [self.link addToRunLoop:[NSRunLoop mainRunLoop] forMode:NSRunLoopCommonModes];
    }
    return self;
}
- (void)stop {
    [self.link invalidate];
    self.link = nil;
    dispatch_async(self.queue, ^{ free(self.tex); self.tex = NULL; });
}
- (void)pan:(UIPanGestureRecognizer *)g {
    CGPoint t = [g translationInView:self];
    [g setTranslation:CGPointZero inView:self];
    self.angle += (float)t.x * 0.02f;
    self.holdUntil = CACurrentMediaTime() + 1.5;     // holds still while you turn it, then spins on
}
- (void)showFile:(NSString *)file orPNG:(NSData *)png {
    int gen = ++self.texGen;
    self.note.text = @"Preparing\u2026";
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        UIImage *img = png ? [UIImage imageWithData:png] : [UIImage imageWithContentsOfFile:file];
        const int side = 1024;
        uint8_t *rgba = img ? PinRGBA(img, side, side) : NULL;
        dispatch_async(self.queue, ^{
            if (gen != self.texGen) { free(rgba); return; }
            free(self.tex);
            self.tex = rgba;
            self.side = side;
            dispatch_async(dispatch_get_main_queue(), ^{ if (gen == self.texGen) self.note.text = rgba ? @"" : @"Couldn't show this picture"; });
        });
    });
}
- (void)frame:(CADisplayLink *)l {
    CFTimeInterval now = CACurrentMediaTime();
    float dt = self.lastTime > 0 ? (float)(now - self.lastTime) : 0;
    self.lastTime = now;
    if (now >= self.holdUntil) self.angle += dt * 6.2831853f / 7.0f;   // one turn every 7 s
    if (self.busy || !self.window) return;
    CGFloat scale = MIN(self.window.screen.scale, 2.0);
    int w = (int)(self.bounds.size.width * scale), h = (int)(self.bounds.size.height * scale);
    if (w < 8 || h < 8) return;
    self.busy = YES;
    float a = self.angle;
    dispatch_async(self.queue, ^{
        uint8_t *tex = self.tex;
        if (!tex) { self.busy = NO; return; }
        self->_out.resize((size_t)w * h * 4);
        self->_z.resize((size_t)w * h);
        PinPreviewRender(&self->_shade, tex, self.side, a, self->_out.data(), w, h, self->_z.data());
        CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
        CGContextRef ctx = CGBitmapContextCreate(self->_out.data(), w, h, 8, w * 4, cs, kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
        CGImageRef cg = ctx ? CGBitmapContextCreateImage(ctx) : NULL;
        if (ctx) CGContextRelease(ctx);
        CGColorSpaceRelease(cs);
        UIImage *ui = cg ? [UIImage imageWithCGImage:cg scale:scale orientation:UIImageOrientationUp] : nil;
        if (cg) CGImageRelease(cg);
        dispatch_async(dispatch_get_main_queue(), ^{
            if (ui) self.imageView.image = ui;
            self.busy = NO;
        });
    });
}
@end

#pragma mark - the library sheet

@interface BFPinLibrary : NSObject <UIGestureRecognizerDelegate>
@property (nonatomic, strong) UIView *overlay, *card;
@property (nonatomic, strong) UIStackView *list;
@property (nonatomic, strong) UILabel *status, *previewName;
@property (nonatomic, strong) UIButton *useButton;
@property (nonatomic, strong) BFPinSpin *spin;
@property (nonatomic, copy) NSString *selected;     // the one in the preview ("" = the game's own pins)
@property (nonatomic, strong) NSCache *thumbs;
@property (nonatomic, strong) NSData *gamePin;      // the game's current pin picture (made when the library opens)
@property (nonatomic) BOOL showing;
+ (instancetype)shared;
- (void)show;
@end

@implementation BFPinLibrary

+ (instancetype)shared {
    static BFPinLibrary *l;
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        l = [BFPinLibrary new];
        l.thumbs = [NSCache new];
        [[NSNotificationCenter defaultCenter] addObserver:l selector:@selector(libraryChanged:) name:@"BFPinLibraryChanged" object:nil];
    });
    return l;
}

- (void)show {
    if (self.showing) return;
    UIView *overlay, *card;
    UIStackView *stack = OSheet(&overlay, &card, YES);
    self.overlay = overlay;
    self.card = card;
    UITapGestureRecognizer *tap = [[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(outsideTap:)];
    tap.cancelsTouchesInView = NO;
    [overlay addGestureRecognizer:tap];

    UIButton *close = [UIButton buttonWithType:UIButtonTypeSystem];
    [close setTitle:@"\u2715" forState:UIControlStateNormal];
    [close setTitleColor:ODim(0.7) forState:UIControlStateNormal];
    close.titleLabel.font = OFont(20, UIFontWeightBold);
    [close addTarget:self action:@selector(hide) forControlEvents:UIControlEventTouchUpInside];
    [stack addArrangedSubview:OStack(@[OLabel(@"Pins", 22, UIFontWeightHeavy, UIColor.whiteColor), [UIView new], close], UILayoutConstraintAxisHorizontal, 8)];
    self.status = OLabel(@"", 13, UIFontWeightSemibold, OYellow());
    [stack addArrangedSubview:self.status];

    UIView *stage = [UIView new];                      // the preview, on a soft panel
    stage.backgroundColor = ODim(0.05);
    stage.layer.cornerRadius = 16;
    stage.clipsToBounds = YES;
    self.spin = [BFPinSpin new];
    self.spin.translatesAutoresizingMaskIntoConstraints = NO;
    [stage addSubview:self.spin];
    self.previewName = OLabel(@"", 15, UIFontWeightBold, UIColor.whiteColor);
    self.previewName.textAlignment = NSTextAlignmentCenter;
    self.previewName.translatesAutoresizingMaskIntoConstraints = NO;
    [stage addSubview:self.previewName];
    [NSLayoutConstraint activateConstraints:@[
        [stage.heightAnchor constraintEqualToConstant:250],
        [self.spin.topAnchor constraintEqualToAnchor:stage.topAnchor constant:8],
        [self.spin.bottomAnchor constraintEqualToAnchor:self.previewName.topAnchor constant:-2],
        [self.spin.centerXAnchor constraintEqualToAnchor:stage.centerXAnchor],
        [self.spin.widthAnchor constraintEqualToConstant:150],
        [self.previewName.leadingAnchor constraintEqualToAnchor:stage.leadingAnchor constant:8],
        [self.previewName.trailingAnchor constraintEqualToAnchor:stage.trailingAnchor constant:-8],
        [self.previewName.bottomAnchor constraintEqualToAnchor:stage.bottomAnchor constant:-10],
    ]];
    [stack addArrangedSubview:stage];
    self.useButton = OButton(@"Use this pin", YES, self, @selector(useSelected));
    [stack addArrangedSubview:self.useButton];
    [stack addArrangedSubview:OLabel(@"Tap a pin to see it turn above (drag it to turn it yourself), then Use this pin. Looks only: all lanes, every mode.",
                                     12, UIFontWeightRegular, ODim(0.55))];
    self.list = OStack(nil, UILayoutConstraintAxisVertical, 8);
    [stack addArrangedSubview:self.list];
    UIStackView *adds = OStack(@[OButton(@"+ From Photos", NO, self, @selector(addFromPhotos)), OButton(@"+ From Files", NO, self, @selector(addFromFiles))],
                               UILayoutConstraintAxisHorizontal, 8);
    adds.distribution = UIStackViewDistributionFillEqually;
    [stack addArrangedSubview:adds];
    [stack addArrangedSubview:OButton(@"Get the wrap template + guide", NO, self, @selector(guide))];
    [stack addArrangedSubview:OLabel(@"Best: draw on the wrap template (2:1, one sheet that wraps around the pin, so no seams). A square picture in the game's own layout works too.",
                                     11, UIFontWeightRegular, ODim(0.45))];
    self.showing = YES;
    self.gamePin = BFGamePinPNG();                     // the game's own pins as they are now (Gold, Rainbow...)
    BFLog(@"pin library: the game's own pin picture %@", self.gamePin ? [NSString stringWithFormat:@"read (%lu bytes)", (unsigned long)self.gamePin.length] : @"couldn't be read, showing the plain pin");
    [self select:PinActiveId() ?: @""];
    OPresent(overlay, card, YES);
    // make the built-in pictures ready in the background, so choosing one is instant
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), ^{
        for (int i = 0; i < kBPPinPresetCount; i++) PinEnsureFile([@"preset." stringByAppendingString:@(kBPPinPresets[i].id)]);
    });
}

- (void)outsideTap:(UITapGestureRecognizer *)g {
    if (![self.card pointInside:[g locationInView:self.card] withEvent:nil]) [self hide];
}

- (void)hide {
    if (!self.showing) return;
    self.showing = NO;
    [self.spin stop];
    self.spin = nil;
    ODismiss(self.overlay);
}

- (void)libraryChanged:(NSNotification *)n {
    if (!self.showing) return;
    NSString *pid = [n.object isKindOfClass:[NSString class]] ? n.object : nil;
    [self select:pid ?: self.selected];
}

// Shows a pin in the preview (it isn't used until "Use this pin").
- (void)select:(NSString *)pid {
    self.selected = pid ?: @"";
    if (!self.selected.length) {
        [self.spin showFile:nil orPNG:self.gamePin ?: [NSData dataWithBytesNoCopy:(void *)kBPPinTemplatePNG length:kBPPinTemplatePNGLen freeWhenDone:NO]];
        self.previewName.text = @"The game's own pins";
    } else {
        NSString *sel = self.selected;
        BFPinSpin *spin = self.spin;
        self.previewName.text = PinEntry(sel)[@"name"];
        if ([[NSFileManager defaultManager] fileExistsAtPath:PinFile(sel)]) [spin showFile:PinFile(sel) orPNG:nil];
        else {
            spin.note.text = @"Preparing\u2026";
            dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
                NSString *f = PinEnsureFile(sel);
                dispatch_async(dispatch_get_main_queue(), ^{ if ([self.selected isEqualToString:sel]) [spin showFile:f orPNG:nil]; });
            });
        }
    }
    [self reload];
}

- (void)reload {
    for (UIView *v in self.list.arrangedSubviews) [v removeFromSuperview];
    [self.list addArrangedSubview:[self row:nil]];
    [self.list addArrangedSubview:OLabel(@"BOWLINGPLUS COLLECTION", 11, UIFontWeightHeavy, ODim(0.45))];
    for (int i = 0; i < kBPPinPresetCount; i++) [self.list addArrangedSubview:[self row:PinEntry([@"preset." stringByAppendingString:@(kBPPinPresets[i].id)])]];
    [self.list addArrangedSubview:OLabel(@"MY PINS", 11, UIFontWeightHeavy, ODim(0.45))];
    NSArray *mine = PinLibLoad();
    for (NSDictionary *e in mine) [self.list addArrangedSubview:[self row:e]];
    if (!mine.count) [self.list addArrangedSubview:OLabel(@"None yet. Add a picture from Photos or Files below.", 12, UIFontWeightRegular, ODim(0.45))];
    NSString *act = PinActiveId() ?: @"";
    self.status.text = act.length ? [NSString stringWithFormat:@"On the pins: %@", PinEntry(act)[@"name"]] : @"The game's own pins";
    BOOL same = [self.selected isEqualToString:act];
    self.useButton.hidden = same;
    [self.useButton setTitle:self.selected.length ? @"Use this pin" : @"Use the game's own pins" forState:UIControlStateNormal];
}

- (UIImage *)thumbFor:(NSDictionary *)e {
    NSString *pid = e[@"id"];
    UIImage *img = [self.thumbs objectForKey:pid];
    if (img) return img;
    __weak BFPinLibrary *weak = self;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_UTILITY, 0), ^{
        const BPPinPreset *p = PinPresetFor(pid);
        UIImage *src = p ? [UIImage imageWithData:[NSData dataWithBytesNoCopy:(void *)p->png length:p->len freeWhenDone:NO]]
                         : ([UIImage imageWithContentsOfFile:PinSrcFile(pid)] ?: [UIImage imageWithContentsOfFile:PinFile(pid)]);
        if (!src) return;
        CGSize sz = CGSizeMake(72, 36);
        UIGraphicsImageRenderer *r = [[UIGraphicsImageRenderer alloc] initWithSize:sz];
        UIImage *t = [r imageWithActions:^(UIGraphicsImageRendererContext *c) {
            [UIColor.whiteColor setFill];
            UIRectFill(CGRectMake(0, 0, sz.width, sz.height));
            CGFloat a = src.size.width / MAX(1, src.size.height);
            CGFloat w = MIN(sz.width, sz.height * a), h = w / a;
            [src drawInRect:CGRectMake((sz.width - w) / 2, (sz.height - h) / 2, w, h)];
        }];
        dispatch_async(dispatch_get_main_queue(), ^{ [weak.thumbs setObject:t forKey:pid]; if (weak.showing) [weak reload]; });
    });
    return nil;
}

- (UIView *)row:(NSDictionary *)e {
    NSString *pid = e[@"id"] ?: @"";
    BOOL active = [pid isEqualToString:PinActiveId() ?: @""];
    BOOL sel = [pid isEqualToString:self.selected];
    UIView *box = [UIView new];
    box.backgroundColor = sel ? [OYellow() colorWithAlphaComponent:0.16] : ODim(0.05);
    box.layer.cornerRadius = 14;
    box.layer.borderWidth = sel ? 1.5 : 0;
    box.layer.borderColor = OYellow().CGColor;
    UILabel *dot = OLabel(active ? @"\u25C9" : @"\u25CB", 20, UIFontWeightBold, active ? OYellow() : ODim(0.4));
    UIImageView *thumb = [UIImageView new];
    thumb.layer.cornerRadius = 6;
    thumb.clipsToBounds = YES;
    thumb.contentMode = UIViewContentModeScaleAspectFill;
    thumb.backgroundColor = ODim(0.9);
    thumb.image = e ? [self thumbFor:e] : nil;
    [thumb.widthAnchor constraintEqualToConstant:e ? 72 : 0].active = YES;
    [thumb.heightAnchor constraintEqualToConstant:36].active = YES;
    thumb.hidden = !e;
    UILabel *name = OLabel(e ? e[@"name"] : @"Off: the game's own pins", 15, UIFontWeightBold, UIColor.whiteColor);
    NSString *subText = !e ? @"No custom picture" : [e[@"preset"] boolValue] ? e[@"sub"] : (active ? @"On the pins" : @"Your picture");
    UIStackView *texts = OStack(@[name, OLabel(subText, 11, UIFontWeightSemibold, ODim(0.5))], UILayoutConstraintAxisVertical, 1);
    NSMutableArray *views = [NSMutableArray arrayWithObjects:dot, thumb, texts, nil];
    if (e && ![e[@"preset"] boolValue]) {
        UIButton *more = [UIButton buttonWithType:UIButtonTypeSystem];
        [more setImage:[UIImage systemImageNamed:@"ellipsis.circle" withConfiguration:[UIImageSymbolConfiguration configurationWithPointSize:24 weight:UIImageSymbolWeightSemibold]] forState:UIControlStateNormal];
        more.tintColor = OYellow();
        more.accessibilityLabel = @"Rename or delete";
        [more.widthAnchor constraintEqualToConstant:44].active = YES;
        [more.heightAnchor constraintEqualToConstant:44].active = YES;
        objc_setAssociatedObject(more, "bpPin", e, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        [more addTarget:self action:@selector(moreTapped:) forControlEvents:UIControlEventTouchUpInside];
        [views addObject:more];
    }
    LibraryRowLayout(dot, thumb, texts, views.count > 3 ? views.lastObject : nil);
    UIStackView *row = OStack(views, UILayoutConstraintAxisHorizontal, 10);
    row.alignment = UIStackViewAlignmentCenter;
    row.translatesAutoresizingMaskIntoConstraints = NO;
    [box addSubview:row];
    [NSLayoutConstraint activateConstraints:@[
        [row.topAnchor constraintEqualToAnchor:box.topAnchor constant:8],
        [row.bottomAnchor constraintEqualToAnchor:box.bottomAnchor constant:-8],
        [row.leadingAnchor constraintEqualToAnchor:box.leadingAnchor constant:12],
        [row.trailingAnchor constraintEqualToAnchor:box.trailingAnchor constant:-6],
        [box.heightAnchor constraintGreaterThanOrEqualToConstant:56],
    ]];
    UITapGestureRecognizer *pick = [[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(pickRow:)];
    pick.delegate = self;
    [box addGestureRecognizer:pick];
    box.accessibilityIdentifier = pid;
    return box;
}

- (BOOL)gestureRecognizer:(UIGestureRecognizer *)g shouldReceiveTouch:(UITouch *)touch {
    for (UIView *v = touch.view; v && v != g.view; v = v.superview)
        if ([v isKindOfClass:[UIControl class]]) return NO;
    return YES;
}

- (void)pickRow:(UITapGestureRecognizer *)g {
    [[UISelectionFeedbackGenerator new] selectionChanged];
    [self select:g.view.accessibilityIdentifier ?: @""];
}

- (void)useSelected {
    NSString *msg = PinUse(self.selected.length ? self.selected : nil);
    [[UIImpactFeedbackGenerator new] impactOccurred];
    OToast(msg);
    [self reload];
}

- (void)moreTapped:(UIButton *)b {
    NSDictionary *e = objc_getAssociatedObject(b, "bpPin");
    if (!e) return;
    __weak BFPinLibrary *weak = self;
    OChoose(e[@"name"], nil, @[
        @{ @"title": @"\u270E  Rename", @"action": ^{ [weak rename:e]; } },
        @{ @"title": @"\u2B06\uFE0E  Share the picture", @"action": ^{ [weak share:e]; } },
        @{ @"title": @"\u2715  Delete", @"destructive": @YES, @"confirm": @YES, @"action": ^{ [weak remove:e]; } },
    ]);
}

- (void)rename:(NSDictionary *)e {
    UIView *overlay, *card;
    UIStackView *stack = OSheet(&overlay, &card, NO);
    [stack addArrangedSubview:OLabel(@"Rename", 19, UIFontWeightHeavy, UIColor.whiteColor)];
    UITextField *field = [UITextField new];
    field.text = e[@"name"];
    field.textColor = UIColor.whiteColor;
    field.font = OFont(17, UIFontWeightSemibold);
    field.backgroundColor = ODim(0.08);
    field.layer.cornerRadius = 10;
    field.leftView = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 10, 10)];
    field.leftViewMode = UITextFieldViewModeAlways;
    field.clearButtonMode = UITextFieldViewModeWhileEditing;
    field.returnKeyType = UIReturnKeyDone;
    [field.heightAnchor constraintEqualToConstant:44].active = YES;
    [stack addArrangedSubview:field];
    __weak UIView *wo = overlay;
    __weak BFPinLibrary *weak = self;
    UIButton *save = OButton(@"Save", YES, nil, nil);
    [save addAction:[UIAction actionWithHandler:^(UIAction *a) {
        NSString *name = [field.text stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
        if (name.length) {
            NSMutableArray *lib = PinLibLoad();
            for (NSUInteger i = 0; i < lib.count; i++)
                if ([lib[i][@"id"] isEqualToString:e[@"id"]]) { NSMutableDictionary *m = [lib[i] mutableCopy]; m[@"name"] = name; lib[i] = m; }
            PinLibSave(lib);
        }
        [field resignFirstResponder];
        ODismiss(wo);
        [weak select:weak.selected];
    }] forControlEvents:UIControlEventTouchUpInside];
    UIButton *cancel = OButton(@"Cancel", NO, nil, nil);
    [cancel addAction:[UIAction actionWithHandler:^(UIAction *a) { [field resignFirstResponder]; ODismiss(wo); }] forControlEvents:UIControlEventTouchUpInside];
    [stack addArrangedSubview:OStack(@[cancel, save], UILayoutConstraintAxisHorizontal, 8)];
    OPresent(overlay, card, NO);
    [field becomeFirstResponder];
}

- (void)share:(NSDictionary *)e {
    NSString *f = [[NSFileManager defaultManager] fileExistsAtPath:PinSrcFile(e[@"id"])] ? PinSrcFile(e[@"id"]) : PinFile(e[@"id"]);
    NSString *dir = [NSTemporaryDirectory() stringByAppendingPathComponent:@"BowlingPlus"];
    [[NSFileManager defaultManager] createDirectoryAtPath:dir withIntermediateDirectories:YES attributes:nil error:nil];
    NSString *out = [dir stringByAppendingPathComponent:[NSString stringWithFormat:@"%@.png", e[@"name"]]];
    [[NSFileManager defaultManager] removeItemAtPath:out error:nil];
    [[NSFileManager defaultManager] copyItemAtPath:f toPath:out error:nil];
    UIActivityViewController *avc = [[UIActivityViewController alloc] initWithActivityItems:@[ [NSURL fileURLWithPath:out] ] applicationActivities:nil];
    avc.completionWithItemsHandler = ^(UIActivityType t, BOOL done, NSArray *r, NSError *err) { ODonePresenting(); };
    OPresentVC(avc);
}

- (void)remove:(NSDictionary *)e {
    NSString *pid = e[@"id"];
    NSMutableArray *lib = PinLibLoad();
    [lib filterUsingPredicate:[NSPredicate predicateWithBlock:^BOOL(NSDictionary *x, NSDictionary *b) { return ![x[@"id"] isEqualToString:pid]; }]];
    PinLibSave(lib);
    [[NSFileManager defaultManager] removeItemAtPath:PinFile(pid) error:nil];
    [[NSFileManager defaultManager] removeItemAtPath:PinSrcFile(pid) error:nil];
    [self.thumbs removeObjectForKey:pid];
    if ([pid isEqualToString:PinLastId()]) {
        [[NSUserDefaults standardUserDefaults] removeObjectForKey:kPinLastKey];
        if (gBF.pinImage) PinUse(nil);
    }
    OToast([NSString stringWithFormat:@"Deleted \"%@\"", e[@"name"]]);
    [self select:[self.selected isEqualToString:pid] ? (PinActiveId() ?: @"") : self.selected];
}

- (void)addFromPhotos { [self add:NO]; }
- (void)addFromFiles { [self add:YES]; }
- (void)add:(BOOL)files {
    __weak BFPinLibrary *weak = self;
    BFPinImagePick(files, ^(NSString *m) { OToast(m); [weak reload]; });
}
- (void)guide { BFPinImageShareGuide(); }
@end

void BFPinShowLibrary(void) { [[BFPinLibrary shared] show]; }

#pragma mark - alley background (1.6.9)

// Your own picture behind the lanes (Game.mm "your own alley background" puts it on the wall's three panels).
// The picture as picked is kept (bg_source.png) and fitted here, the way you choose, to the wall's 2820:850 shape
// (bg_image.png, 2048 x 617), which is the file the game side watches.
static NSString *const kBgFitKey = @"BowlingPlus.bgFit";   // 0 fill, 1 fit, 2 stretch, 3 tile
static const CGFloat kBgW = 2048, kBgH = 617;
static NSString *BgSourcePath(void) { return [[NS(BFBgImagePath()) stringByDeletingLastPathComponent] stringByAppendingPathComponent:@"bg_source.png"]; }
static NSInteger BgFitMode(void) { return [[NSUserDefaults standardUserDefaults] integerForKey:kBgFitKey]; }
static NSArray<NSString *> *BgFitNames(void) { return @[ @"Fill", @"Fit", @"Stretch", @"Tile" ]; }

static UIImage *BgFitted(UIImage *src, NSInteger mode) {
    CGSize out = CGSizeMake(kBgW, kBgH);
    CGFloat sw = MAX(1, src.size.width), sh = MAX(1, src.size.height);
    UIGraphicsImageRendererFormat *fmt = [UIGraphicsImageRendererFormat defaultFormat];
    fmt.scale = 1;
    fmt.opaque = YES;
    UIImage *soft = nil;
    if (mode == 1) {                                  // Fit: the picture over a soft, darker blur of itself
        CGSize tiny = CGSizeMake(40, 12);
        CGFloat s = MAX(tiny.width / sw, tiny.height / sh);
        soft = [[[UIGraphicsImageRenderer alloc] initWithSize:tiny format:fmt] imageWithActions:^(UIGraphicsImageRendererContext *c) {
            [src drawInRect:CGRectMake((tiny.width - sw * s) / 2, (tiny.height - sh * s) / 2, sw * s, sh * s)];
        }];
    }
    return [[[UIGraphicsImageRenderer alloc] initWithSize:out format:fmt] imageWithActions:^(UIGraphicsImageRendererContext *c) {
        CGContextSetInterpolationQuality(c.CGContext, kCGInterpolationHigh);
        [UIColor.blackColor setFill];
        UIRectFill(CGRectMake(0, 0, out.width, out.height));
        if (mode == 2) { [src drawInRect:CGRectMake(0, 0, out.width, out.height)]; return; }
        if (mode == 3) {                              // Tile: full height, repeated from the middle outwards
            CGFloat tw = sw * out.height / sh;
            CGFloat x = (out.width - tw) / 2;
            while (x > 0) x -= tw;
            for (; x < out.width; x += tw) [src drawInRect:CGRectMake(x, 0, tw, out.height)];
            return;
        }
        if (mode == 1) {
            [soft drawInRect:CGRectMake(0, 0, out.width, out.height)];
            [[UIColor colorWithWhite:0 alpha:0.35] setFill];
            UIRectFillUsingBlendMode(CGRectMake(0, 0, out.width, out.height), kCGBlendModeNormal);
        }
        CGFloat s = mode == 1 ? MIN(out.width / sw, out.height / sh) : MAX(out.width / sw, out.height / sh);
        [src drawInRect:CGRectMake((out.width - sw * s) / 2, (out.height - sh * s) / 2, sw * s, sh * s)];
    }];
}

static NSString *BgSave(NSInteger mode) {             // bg_source.png -> bg_image.png
    UIImage *src = [UIImage imageWithContentsOfFile:BgSourcePath()];
    if (!src) return @"Pick a picture first.";
    NSData *png = UIImagePNGRepresentation(BgFitted(src, mode));
    [[NSFileManager defaultManager] createDirectoryAtPath:NS(BFBgImagePath()).stringByDeletingLastPathComponent withIntermediateDirectories:YES attributes:nil error:nil];
    if (!png || ![png writeToFile:NS(BFBgImagePath()) atomically:YES]) return @"Couldn't save the picture.";
    return [NSString stringWithFormat:@"Alley background: %@", BgFitNames()[MIN(MAX(mode, 0), 3)]];
}

NSString *BFBgStatus(void) {
    BOOL have = [[NSFileManager defaultManager] fileExistsAtPath:NS(BFBgImagePath())];
    if (!gBF.bgImage || !have) return have ? @"Your picture is saved. Turn the switch on to use it." : @"The room's own picture.";
    return [NSString stringWithFormat:@"Your picture (%@)%@", BgFitNames()[MIN(MAX(BgFitMode(), 0), 3)], gBF.bgTitle ? @", with the alley name" : @""];
}

@interface BFBgSheet : NSObject
@property (nonatomic, strong) UIView *overlay, *card;
@property (nonatomic, strong) UIImageView *preview;
@property (nonatomic, strong) UILabel *status, *empty;
@property (nonatomic, strong) UISwitch *onSwitch, *titleSwitch;
@property (nonatomic, strong) UISegmentedControl *fit;
@property (nonatomic) BOOL showing;
@end

@implementation BFBgSheet
+ (instancetype)shared { static BFBgSheet *s; static dispatch_once_t o; dispatch_once(&o, ^{ s = [BFBgSheet new]; }); return s; }

static UIView *BgRow(NSString *title, NSString *help, UIView *control) {
    UILabel *t = OLabel(title, 15, UIFontWeightBold, UIColor.whiteColor);
    UILabel *h = OLabel(help, 11, UIFontWeightRegular, ODim(0.5));
    UIStackView *texts = OStack(@[t, h], UILayoutConstraintAxisVertical, 2);
    UIStackView *row = OStack(@[texts, control], UILayoutConstraintAxisHorizontal, 10);
    row.alignment = UIStackViewAlignmentCenter;
    return row;
}

- (void)show {
    if (self.showing) return;
    UIView *overlay, *card;
    UIStackView *stack = OSheet(&overlay, &card, YES);
    self.overlay = overlay;
    self.card = card;
    UIButton *close = [UIButton buttonWithType:UIButtonTypeSystem];
    [close setTitle:@"\u2715" forState:UIControlStateNormal];
    [close setTitleColor:ODim(0.7) forState:UIControlStateNormal];
    close.titleLabel.font = OFont(20, UIFontWeightBold);
    [close addTarget:self action:@selector(hide) forControlEvents:UIControlEventTouchUpInside];
    [stack addArrangedSubview:OStack(@[OLabel(@"Alley background", 22, UIFontWeightHeavy, UIColor.whiteColor), [UIView new], close], UILayoutConstraintAxisHorizontal, 8)];
    self.status = OLabel(@"", 13, UIFontWeightSemibold, OYellow());
    [stack addArrangedSubview:self.status];
    UIView *frame = [UIView new];
    frame.backgroundColor = ODim(0.06);
    frame.layer.cornerRadius = 12;
    frame.clipsToBounds = YES;
    self.preview = [UIImageView new];
    self.preview.contentMode = UIViewContentModeScaleAspectFill;
    self.preview.translatesAutoresizingMaskIntoConstraints = NO;
    [frame addSubview:self.preview];
    self.empty = OLabel(@"The room's own picture", 13, UIFontWeightSemibold, ODim(0.5));
    self.empty.textAlignment = NSTextAlignmentCenter;
    self.empty.translatesAutoresizingMaskIntoConstraints = NO;
    [frame addSubview:self.empty];
    [NSLayoutConstraint activateConstraints:@[
        [frame.heightAnchor constraintEqualToAnchor:frame.widthAnchor multiplier:850.0 / 2820.0],
        [self.preview.topAnchor constraintEqualToAnchor:frame.topAnchor],
        [self.preview.bottomAnchor constraintEqualToAnchor:frame.bottomAnchor],
        [self.preview.leadingAnchor constraintEqualToAnchor:frame.leadingAnchor],
        [self.preview.trailingAnchor constraintEqualToAnchor:frame.trailingAnchor],
        [self.empty.centerXAnchor constraintEqualToAnchor:frame.centerXAnchor],
        [self.empty.centerYAnchor constraintEqualToAnchor:frame.centerYAnchor],
    ]];
    [stack addArrangedSubview:frame];
    self.onSwitch = [UISwitch new];
    self.onSwitch.onTintColor = OYellow();
    [self.onSwitch addTarget:self action:@selector(onChanged) forControlEvents:UIControlEventValueChanged];
    [stack addArrangedSubview:BgRow(@"Use my picture", @"Behind the lanes, on every lane. Looks only.", self.onSwitch)];
    self.fit = [[UISegmentedControl alloc] initWithItems:BgFitNames()];
    self.fit.selectedSegmentIndex = BgFitMode();
    self.fit.selectedSegmentTintColor = OYellow();
    [self.fit setTitleTextAttributes:@{ NSForegroundColorAttributeName: UIColor.blackColor } forState:UIControlStateSelected];
    [self.fit setTitleTextAttributes:@{ NSForegroundColorAttributeName: UIColor.whiteColor } forState:UIControlStateNormal];
    [self.fit addTarget:self action:@selector(fitChanged) forControlEvents:UIControlEventValueChanged];
    [stack addArrangedSubview:self.fit];
    [stack addArrangedSubview:OLabel(@"Fill: covers the wall, cutting the edges off. Fit: all of it, on a soft blur of itself. Stretch: all of it, squeezed to the wall. Tile: repeated across.", 11, UIFontWeightRegular, ODim(0.45))];
    self.titleSwitch = [UISwitch new];
    self.titleSwitch.onTintColor = OYellow();
    [self.titleSwitch addTarget:self action:@selector(titleChanged) forControlEvents:UIControlEventValueChanged];
    [stack addArrangedSubview:BgRow(@"Show the alley name", @"Keeps the room's name (Orange Tenpin Bowl...) on top of your picture.", self.titleSwitch)];
    UIStackView *adds = OStack(@[OButton(@"+ From Photos", NO, self, @selector(fromPhotos)), OButton(@"+ From Files", NO, self, @selector(fromFiles))], UILayoutConstraintAxisHorizontal, 8);
    adds.distribution = UIStackViewDistributionFillEqually;
    [stack addArrangedSubview:adds];
    [stack addArrangedSubview:OLabel(@"Best: a wide picture, about 3.3 : 1 (for example 2820 x 850).", 11, UIFontWeightRegular, ODim(0.45))];
    UITapGestureRecognizer *tap = [[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(outside:)];
    tap.cancelsTouchesInView = NO;
    [overlay addGestureRecognizer:tap];
    self.showing = YES;
    [self refresh];
    OPresent(overlay, card, YES);
}
- (void)outside:(UITapGestureRecognizer *)g { if (![self.card pointInside:[g locationInView:self.card] withEvent:nil]) [self hide]; }
- (void)hide { if (!self.showing) return; self.showing = NO; ODismiss(self.overlay); }
- (void)refresh {
    UIImage *img = [UIImage imageWithContentsOfFile:NS(BFBgImagePath())];
    self.preview.image = img;
    self.preview.alpha = gBF.bgImage ? 1 : 0.35;
    self.empty.hidden = img != nil;
    self.onSwitch.on = gBF.bgImage;
    self.titleSwitch.on = gBF.bgTitle;
    self.fit.selectedSegmentIndex = BgFitMode();
    self.status.text = BFBgStatus();
}
- (void)onChanged {
    if (self.onSwitch.on && ![[NSFileManager defaultManager] fileExistsAtPath:NS(BFBgImagePath())]) { self.onSwitch.on = NO; [self fromPhotos]; return; }
    gBF.bgImage = self.onSwitch.on;
    BFSaveConfig();
    [self refresh];
}
- (void)titleChanged { gBF.bgTitle = self.titleSwitch.on; BFSaveConfig(); [self refresh]; }
- (void)fitChanged {
    [[NSUserDefaults standardUserDefaults] setInteger:self.fit.selectedSegmentIndex forKey:kBgFitKey];
    if ([[NSFileManager defaultManager] fileExistsAtPath:BgSourcePath()]) OToast(BgSave(self.fit.selectedSegmentIndex));
    [self refresh];
}
- (void)picked:(UIImage *)img {
    NSData *d = UIImagePNGRepresentation(img);
    [[NSFileManager defaultManager] createDirectoryAtPath:BgSourcePath().stringByDeletingLastPathComponent withIntermediateDirectories:YES attributes:nil error:nil];
    if (!d || ![d writeToFile:BgSourcePath() atomically:YES]) { OToast(@"Couldn't save the picture."); return; }
    NSString *msg = BgSave(BgFitMode());
    gBF.bgImage = YES;
    BFSaveConfig();
    OToast(msg);
    [self refresh];
}
- (void)fromPhotos { __weak BFBgSheet *w = self; PickPicture(NO, ^(NSString *m) { OToast(m); }, ^(UIImage *img) { [w picked:img]; }); }
- (void)fromFiles { __weak BFBgSheet *w = self; PickPicture(YES, ^(NSString *m) { OToast(m); }, ^(UIImage *img) { [w picked:img]; }); }
@end

void BFBgShowSheet(void) { [[BFBgSheet shared] show]; }
