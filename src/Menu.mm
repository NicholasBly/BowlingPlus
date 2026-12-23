#import <UIKit/UIKit.h>
#import <objc/runtime.h>
#import "BFShared.h"
#import "Theme.h"
#include "Trajectory.h"
#import "Logo.h"
#include "SpinInput.h"
#include "QuickBar.h"
#include <math.h>

// The menu is plain UIKit drawn on top of the game. Nothing is on screen until you shake.
//
// Layout: one card per topic (collapsible), rows with a switch on the right. Descriptions stay hidden so the menu
// stays short: the (i) button in the header shows all of them, and tapping a row's title shows just that one.

static UIColor *Accent(void) { return BPAccent(); }   // the look: Theme.h
static UIColor *Dim(CGFloat a) { return [UIColor colorWithWhite:1.0 alpha:a]; }
static UIColor *PanelColor(void) { return BPCardColor(); }
static const void *kHelpKey = &kHelpKey;          // associated-object key: a row title -> its description label

NSString *BFPinsText(uint16_t mask) {             // 0x240 -> "7-10"
    mask &= BF_ALL_PINS;
    if (mask == BF_ALL_PINS) return @"a full rack";
    NSMutableArray<NSString *> *pins = [NSMutableArray array];
    for (int i = 0; i < 10; i++) if (mask & (1u << i)) [pins addObject:[NSString stringWithFormat:@"%d", i + 1]];
    return pins.count ? [pins componentsJoinedByString:@"-"] : @"no pins";
}

static UIViewController *TopController(void);   // defined lower down; used by backupTapped

static UIWindow *HostWindow(void) {
    UIWindow *fallback = nil;
    for (UIScene *scene in [UIApplication sharedApplication].connectedScenes) {
        if (![scene isKindOfClass:[UIWindowScene class]]) continue;
        for (UIWindow *w in ((UIWindowScene *)scene).windows) {
            if (w.isKeyWindow) return w;
            if (!fallback && !w.hidden) fallback = w;
        }
    }
    if (!fallback) fallback = [UIApplication sharedApplication].windows.firstObject;
    return fallback;
}

// The custom ball in use, spinning (BallTexture.h's preview via BFBallPreview), rendered on a background queue
// 30 times a second while it's on screen. Drag to turn it.
@interface BFBallSpin : UIView
@property (nonatomic, strong) UIImageView *imageView;
@property (nonatomic, strong) CADisplayLink *link;
@property (nonatomic) dispatch_queue_t queue;
@property (nonatomic) CFTimeInterval lastTime, holdUntil;
@property (atomic) float angle;
@property (atomic) BOOL busy, has;
- (void)reload;
@end

@implementation BFBallSpin {
    std::vector<uint8_t> _out;
}
- (instancetype)init {
    if ((self = [super initWithFrame:CGRectZero])) {
        self.queue = dispatch_queue_create("bowlingplus.ballspin", DISPATCH_QUEUE_SERIAL);
        self.imageView = [UIImageView new];
        self.imageView.contentMode = UIViewContentModeScaleAspectFit;
        self.imageView.translatesAutoresizingMaskIntoConstraints = NO;
        [self addSubview:self.imageView];
        [NSLayoutConstraint activateConstraints:@[
            [self.imageView.topAnchor constraintEqualToAnchor:self.topAnchor],
            [self.imageView.bottomAnchor constraintEqualToAnchor:self.bottomAnchor],
            [self.imageView.centerXAnchor constraintEqualToAnchor:self.centerXAnchor],
            [self.imageView.widthAnchor constraintEqualToAnchor:self.heightAnchor],
        ]];
        [self addGestureRecognizer:[[UIPanGestureRecognizer alloc] initWithTarget:self action:@selector(pan:)]];
        self.link = [CADisplayLink displayLinkWithTarget:self selector:@selector(frame:)];
        self.link.preferredFramesPerSecond = 30;
        [self.link addToRunLoop:[NSRunLoop mainRunLoop] forMode:NSRunLoopCommonModes];
    }
    return self;
}
- (void)reload { self.has = YES; }
- (void)pan:(UIPanGestureRecognizer *)g {
    CGPoint t = [g translationInView:self];
    [g setTranslation:CGPointZero inView:self];
    self.angle += (float)t.x * 0.02f;
    self.holdUntil = CACurrentMediaTime() + 1.5;
}
- (void)frame:(CADisplayLink *)l {
    CFTimeInterval now = CACurrentMediaTime();
    float dt = self.lastTime > 0 ? (float)(now - self.lastTime) : 0;
    self.lastTime = now;
    if (now >= self.holdUntil) self.angle += dt * 6.2831853f / 6.0f;   // one turn every 6 s
    if (self.busy || !self.has || !self.window || self.hidden) return;   // the menu closed: nothing to draw
    CGFloat scale = MIN(self.window.screen.scale, 2.0);
    int side = (int)(self.bounds.size.height * scale);
    if (side < 8) return;
    self.busy = YES;
    float a = self.angle;
    dispatch_async(self.queue, ^{
        self->_out.resize((size_t)side * side * 4);
        if (!BFBallPreview(a, self->_out.data(), side, side)) { self.has = NO; self.busy = NO; return; }
        for (size_t i = 0; i < (size_t)side * side; i++) {   // premultiply for Core Graphics
            uint8_t *q = &self->_out[i * 4];
            if (q[3] < 255) for (int k = 0; k < 3; k++) q[k] = (uint8_t)(q[k] * q[3] / 255);
        }
        CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
        CGContextRef ctx = CGBitmapContextCreate(self->_out.data(), side, side, 8, side * 4, cs, kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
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

@interface BFMenu : NSObject <UITextFieldDelegate>
@property (nonatomic, strong) UIView *menuOverlay;
@property (nonatomic, strong) UIView *card;
@property (nonatomic, strong) NSLayoutConstraint *cardCenterY;
@property (nonatomic, strong) UILabel *statusLabel, *ballLabel, *speedLabel, *arsenalLabel;
@property (nonatomic, strong) UISwitch *skinSwitch, *pinSwitch, *spareSwitch, *autoSwitch;
@property (nonatomic, strong) UILabel *autoLabel, *fpsLabel, *oilLabel;
@property (nonatomic, strong) UISwitch *oilMirrorSwitch, *oilBreakSwitch, *oilInvisSwitch, *oilThickSwitch;
@property (nonatomic, strong) UIButton *updateButton, *helpButton;
@property (nonatomic, strong) UISwitch *pinImageSwitch;
@property (nonatomic, strong) UILabel *pinImageLabel;
@property (nonatomic, strong) UISwitch *bgSwitch, *pinPhysSwitch, *pinRateSwitch, *noTapSwitch;
@property (nonatomic, strong) UISlider *pinFricSlider;
@property (nonatomic, strong) UILabel *pinFricLabel, *pinPhysStats;
@property (nonatomic, strong) UILabel *bgLabel;
@property (nonatomic, copy) NSString *updateURL;
@property (nonatomic, strong) UIButton *oilColorButton;
@property (nonatomic, strong) UISwitch *specSwitch, *fpsSwitch, *unstickSwitch, *ipv4Switch, *menuButtonSwitch, *ringerSwitch;
@property (nonatomic, strong) UIButton *autoButton, *skipButton, *debugButton, *logButton, *netButton;
@property (nonatomic, strong) UISlider *speedSlider, *spinSlider;
@property (nonatomic, strong) UILabel *spinLabel;
@property (nonatomic, strong) UISwitch *loftSwipeSwitch, *backupSwitch;
@property (nonatomic, strong) UISwitch *hideStatsSwitch, *loftHudSwitch, *rampsSwitch, *roRampsSwitch, *roStoolsSwitch, *roGatesSwitch;
@property (nonatomic, strong) UISwitch *oilRealSwitch, *keepOilSwitch, *oilRingsSwitch, *wipeAutoSwitch;   // 1.7.7 realistic oil
@property (nonatomic, strong) NSArray<UISwitch *> *quickSwitches;      // 1.7.8: the Quick bar's buttons (tag = BP_QB_* bit)
@property (nonatomic, strong) UISegmentedControl *tabs;                // 1.7.8: Play / Oil / Look / Setup
@property (nonatomic, strong) UIView *tabLine;                           // the cyan line under the open tab
@property (nonatomic, strong) NSLayoutConstraint *tabLineX;
@property (nonatomic, strong) UISwitch *trajSwitch, *trajFadeSwitch, *notchSwitch;      // 1.7.9 trajectory line, replay notch
@property (nonatomic, strong) UISwitch *keepBoardSwitch, *camStillSwitch, *autoAdvanceSwitch;   // 1.8.1 keep board, camera, skip
@property (nonatomic, strong) UISlider *trajAlphaSlider, *trajWidthSlider, *trajLengthSlider;
@property (nonatomic, strong) UILabel *trajAlphaLabel, *trajWidthLabel, *trajLengthLabel;
@property (nonatomic, strong) NSArray<UIButton *> *trajSwatches;        // one per BP_TRAJ_* color (tag = the color)
@property (nonatomic, strong) NSMutableArray<UIView *> *tabCards;      // every card, its tab in .tag (1000 + tab)
@property (nonatomic, strong) UILabel *oilBallLabel;
@property (nonatomic, strong) UIButton *oilWearButton;
@property (nonatomic, strong) UISlider *loftSlider;
@property (nonatomic, strong) UILabel *loftLabel, *rampsLabel;
@property (nonatomic, strong) UIButton *arsSortButton;
@property (nonatomic, strong) UITextField *searchField, *ballField;
@property (nonatomic, strong) UILabel *ballStatus;
@property (nonatomic, strong) UIStackView *ballListStack, *ballPicStack, *rackStack;
@property (nonatomic, strong) NSArray *ballList;   // BFBallListJson's balls (each ball's own Drill and RG / diff)
@property (nonatomic, strong) NSArray *racks;      // BFRackListJson's presets
@property (nonatomic, strong) NSDictionary *ballRgFor;   // the ball in use, for the RG / diff button
@property (nonatomic) BOOL ballsOpen, ballDetailsOpen;   // 2.0.1: Your balls (folded at first) and the shown ball's details
@property (nonatomic, strong) UILabel *ballRackLabel, *ballDetails;
@property (nonatomic, strong) UIView *ballSpin;
@property (nonatomic, strong) NSArray *ballPresets;
@property (nonatomic, strong) UISwitch *realCoreSwitch;
@property (nonatomic, strong) NSTimer *refreshTimer;
@property (nonatomic, strong) NSMutableArray<UILabel *> *helpLabels;
@property (nonatomic) BOOL menuShowing;
@property (nonatomic, strong) UIView *pickerOverlay;
@property (nonatomic, strong) NSMutableArray<UIButton *> *pinButtons;
@property (nonatomic, strong) UIButton *rackButton;
@property (nonatomic, strong) UIButton *resumeButton;
@property (nonatomic, strong) UILabel *pickerTitle, *pickerHint;
@property (nonatomic) uint16_t pickerMask;
@property (nonatomic) BOOL pickerOneShot;
+ (instancetype)shared;
- (void)openReleaseTap:(NSString *)what;   // the release window's Drill / RG / diff copies (BFReleaseTapAt)
- (BOOL)menuVisible;
- (void)showMenu;
- (void)hideMenu;
- (void)showPickerWithMask:(uint16_t)mask oneShot:(BOOL)oneShot;
- (void)hidePicker;
- (BOOL)pickerVisible;
@end

@implementation BFMenu

+ (instancetype)shared {
    static BFMenu *m;
    static dispatch_once_t once;
    dispatch_once(&once, ^{ m = [BFMenu new]; });
    return m;
}

- (instancetype)init {
    if ((self = [super init])) {
        NSNotificationCenter *nc = [NSNotificationCenter defaultCenter];
        [nc addObserver:self selector:@selector(keyboardChanged:) name:UIKeyboardWillChangeFrameNotification object:nil];
        [nc addObserver:self selector:@selector(keyboardHidden:) name:UIKeyboardWillHideNotification object:nil];
    }
    return self;
}

#pragma mark - little UI helpers

- (UILabel *)label:(NSString *)text size:(CGFloat)size weight:(UIFontWeight)weight color:(UIColor *)color {
    UILabel *l = [UILabel new];
    l.text = text;
    l.font = BPFont(size, weight);
    l.textColor = color;
    l.numberOfLines = 0;
    return l;
}

- (UIStackView *)hstack:(NSArray<UIView *> *)views spacing:(CGFloat)spacing {
    UIStackView *s = [[UIStackView alloc] initWithArrangedSubviews:views];
    s.axis = UILayoutConstraintAxisHorizontal;
    s.spacing = spacing;
    s.alignment = UIStackViewAlignmentCenter;
    return s;
}

- (UIStackView *)vstack {
    UIStackView *s = [UIStackView new];
    s.axis = UILayoutConstraintAxisVertical;
    s.spacing = 14;
    s.translatesAutoresizingMaskIntoConstraints = NO;
    s.layoutMargins = UIEdgeInsetsMake(18, 18, 18, 18);
    s.layoutMarginsRelativeArrangement = YES;
    return s;
}

- (UIView *)cardView {
    UIView *card = [UIView new];
    card.translatesAutoresizingMaskIntoConstraints = NO;
    BPFrost(card, 20);                               // frosted glass, cyan edge and glow (Theme.mm)
    return card;
}

- (UISwitch *)switchOn:(BOOL)on action:(SEL)action {
    UISwitch *s = [BPSwitch new];                    // glows while on
    s.on = on;
    [s addTarget:self action:action forControlEvents:UIControlEventValueChanged];
    return s;
}

- (UIButton *)button:(NSString *)title filled:(BOOL)filled small:(BOOL)small action:(SEL)action {
    UIButton *b = [UIButton buttonWithType:UIButtonTypeSystem];
    [b setTitle:title forState:UIControlStateNormal];
    [b setTitleColor:filled ? UIColor.whiteColor : Accent() forState:UIControlStateNormal];
    b.titleLabel.font = BPFont(small ? 13 : 15, UIFontWeightSemibold);
    b.titleLabel.adjustsFontSizeToFitWidth = YES;
    b.backgroundColor = filled ? Accent() : UIColor.clearColor;
    b.layer.cornerRadius = small ? 16 : 19;          // pills
    b.layer.borderWidth = filled ? 0 : 1;
    b.layer.borderColor = Accent().CGColor;
    if (filled) BPGlow(b, 8, 0.5);
    b.contentEdgeInsets = small ? UIEdgeInsetsMake(8, 6, 8, 6) : UIEdgeInsetsMake(10, 14, 10, 14);
    [b addTarget:self action:action forControlEvents:UIControlEventTouchUpInside];
    return b;
}

- (UIButton *)linkButton:(NSString *)title url:(NSString *)url {
    UIButton *b = [UIButton buttonWithType:UIButtonTypeSystem];
    NSDictionary *attrs = @{ NSFontAttributeName: BPFont(13, UIFontWeightBold),
                             NSForegroundColorAttributeName: Accent(),
                             NSUnderlineStyleAttributeName: @(NSUnderlineStyleSingle) };
    [b setAttributedTitle:[[NSAttributedString alloc] initWithString:title attributes:attrs] forState:UIControlStateNormal];
    if (url) [b addAction:[UIAction actionWithHandler:^(UIAction *a) {
        [[UIApplication sharedApplication] openURL:[NSURL URLWithString:url] options:@{} completionHandler:nil];
    }] forControlEvents:UIControlEventTouchUpInside];
    return b;
}

#pragma mark - rows, cells and cards

// A row: title (and a dim (i) when it has a description), the control on the right. The description sits under
// it, hidden until you ask for it: the header's (i) shows all of them, tapping this title shows just this one.
- (UIView *)row:(NSString *)title help:(NSString *)help control:(UIView *)control {
    UIFont *tf = BPFont(16, UIFontWeightSemibold);
    UILabel *t = [self label:title size:16 weight:UIFontWeightSemibold color:UIColor.whiteColor];
    UILabel *h = nil;
    if (help.length) {
        NSMutableAttributedString *as = [[NSMutableAttributedString alloc] initWithString:title attributes:@{ NSFontAttributeName: tf, NSForegroundColorAttributeName: UIColor.whiteColor }];
        [as appendAttributedString:[[NSAttributedString alloc] initWithString:@"  \u24D8" attributes:@{ NSFontAttributeName: BPFont(14, UIFontWeightRegular), NSForegroundColorAttributeName: Dim(0.38) }]];
        t.attributedText = as;
        h = [self label:help size:12 weight:UIFontWeightRegular color:Dim(0.6)];
        h.hidden = !gBF.menuHelp;
        [self.helpLabels addObject:h];
        t.userInteractionEnabled = YES;
        UITapGestureRecognizer *tap = [[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(titleTapped:)];
        [t addGestureRecognizer:tap];
        objc_setAssociatedObject(t, kHelpKey, h, OBJC_ASSOCIATION_ASSIGN);
    }
    NSMutableArray *top = [NSMutableArray arrayWithObject:t];
    if (control) {
        [top addObject:control];
        [control setContentHuggingPriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];
        [control setContentCompressionResistancePriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];
    }
    UIStackView *topRow = [self hstack:top spacing:12];
    UIStackView *v = [[UIStackView alloc] initWithArrangedSubviews:h ? @[topRow, h] : @[topRow]];
    v.axis = UILayoutConstraintAxisVertical;
    v.spacing = 6;
    return v;
}

- (void)titleTapped:(UITapGestureRecognizer *)g {
    UILabel *h = objc_getAssociatedObject(g.view, kHelpKey);
    if (!h) return;
    [UIView animateWithDuration:0.2 animations:^{
        h.hidden = !h.hidden;
        [self.card layoutIfNeeded];
    }];
}

- (void)helpToggled {
    gBF.menuHelp = !gBF.menuHelp;
    BFSaveConfig();
    [self syncHelpButton];
    [UIView animateWithDuration:0.2 animations:^{
        for (UILabel *h in self.helpLabels) h.hidden = !gBF.menuHelp;
        [self.card layoutIfNeeded];
    }];
}

- (void)syncHelpButton {
    UIImageSymbolConfiguration *cfg = [UIImageSymbolConfiguration configurationWithPointSize:17 weight:UIImageSymbolWeightSemibold];
    [self.helpButton setImage:[UIImage systemImageNamed:gBF.menuHelp ? @"info.circle.fill" : @"info.circle" withConfiguration:cfg] forState:UIControlStateNormal];
    self.helpButton.tintColor = gBF.menuHelp ? Accent() : Dim(0.7);
    self.helpButton.backgroundColor = gBF.menuHelp ? [Accent() colorWithAlphaComponent:0.16] : Dim(0.08);
}

// pads a row into a cell of a card
- (UIView *)cell:(UIView *)content {
    UIStackView *c = [[UIStackView alloc] initWithArrangedSubviews:@[content]];
    c.axis = UILayoutConstraintAxisVertical;
    c.layoutMargins = UIEdgeInsetsMake(12, 14, 12, 14);
    c.layoutMarginsRelativeArrangement = YES;
    return c;
}

- (UIView *)cellForLabel:(UILabel *)l {            // a small status line that disappears when empty
    return [self cell:l];
}

// A titled card holding cells. Tap its header to fold it.
- (UIView *)group:(NSString *)title icon:(NSString *)icon key:(NSString *)key open:(BOOL)defOpen cells:(NSArray<UIView *> *)cells {
    NSUserDefaults *ud = [NSUserDefaults standardUserDefaults];
    NSString *dk = [@"BowlingPlus.menuOpen." stringByAppendingString:key];
    BOOL open = [ud objectForKey:dk] ? [ud boolForKey:dk] : defOpen;

    UILabel *head = [self label:[NSString stringWithFormat:@"%@  %@", icon, title] size:16 weight:UIFontWeightSemibold color:Accent()];
    UILabel *chev = [self label:@"\u203A" size:22 weight:UIFontWeightBold color:Dim(0.45)];
    chev.transform = open ? CGAffineTransformMakeRotation(M_PI_2) : CGAffineTransformIdentity;
    [chev setContentHuggingPriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];
    UIStackView *headRow = [self hstack:@[head, chev] spacing:8];
    headRow.userInteractionEnabled = NO;
    headRow.translatesAutoresizingMaskIntoConstraints = NO;
    UIButton *headButton = [UIButton buttonWithType:UIButtonTypeCustom];
    [headButton addSubview:headRow];
    [NSLayoutConstraint activateConstraints:@[
        [headRow.leadingAnchor constraintEqualToAnchor:headButton.leadingAnchor constant:14],
        [headRow.trailingAnchor constraintEqualToAnchor:headButton.trailingAnchor constant:-14],
        [headRow.topAnchor constraintEqualToAnchor:headButton.topAnchor constant:10],
        [headRow.bottomAnchor constraintEqualToAnchor:headButton.bottomAnchor constant:-4],
        [headButton.heightAnchor constraintGreaterThanOrEqualToConstant:40],
    ]];

    UIView *panel = [UIView new];
    panel.backgroundColor = PanelColor();
    panel.layer.cornerRadius = 12;
    panel.clipsToBounds = YES;
    UIStackView *inner = [UIStackView new];
    inner.axis = UILayoutConstraintAxisVertical;
    inner.spacing = 0;
    inner.translatesAutoresizingMaskIntoConstraints = NO;
    for (NSUInteger i = 0; i < cells.count; i++) {
        if (i) {
            UIView *sep = [UIView new];
            sep.backgroundColor = Dim(0.07);
            [sep.heightAnchor constraintEqualToConstant:1].active = YES;
            [inner addArrangedSubview:sep];
        }
        [inner addArrangedSubview:cells[i]];
    }
    UIStackView *whole = [[UIStackView alloc] initWithArrangedSubviews:@[headButton, inner]];   // the title, then the rows
    whole.axis = UILayoutConstraintAxisVertical;
    whole.translatesAutoresizingMaskIntoConstraints = NO;
    [panel addSubview:whole];
    [NSLayoutConstraint activateConstraints:@[
        [whole.topAnchor constraintEqualToAnchor:panel.topAnchor], [whole.bottomAnchor constraintEqualToAnchor:panel.bottomAnchor],
        [whole.leadingAnchor constraintEqualToAnchor:panel.leadingAnchor], [whole.trailingAnchor constraintEqualToAnchor:panel.trailingAnchor],
    ]];
    inner.hidden = !open;

    __weak BFMenu *weak = self;
    [headButton addAction:[UIAction actionWithHandler:^(UIAction *a) {
        BOOL nowOpen = inner.hidden;
        [ud setBool:nowOpen forKey:dk];
        [UIView animateWithDuration:0.22 animations:^{
            inner.hidden = !nowOpen;
            chev.transform = nowOpen ? CGAffineTransformMakeRotation(M_PI_2) : CGAffineTransformIdentity;
            [weak.card layoutIfNeeded];
        }];
    }] forControlEvents:UIControlEventTouchUpInside];

    return panel;
}

// title + live value + reset button, the slider, and a description
- (UIView *)sliderCell:(NSString *)title value:(UILabel *)value reset:(SEL)reset slider:(UISlider *)slider help:(NSString *)help {
    [value setContentHuggingPriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];
    UIButton *r = [self button:@"Reset" filled:NO small:YES action:reset];
    [r setContentHuggingPriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];
    UIView *head = [self row:title help:help control:nil];     // gives the (i) and the description
    UIStackView *headStack = (UIStackView *)head;
    UIStackView *topRow = (UIStackView *)headStack.arrangedSubviews.firstObject;
    [topRow addArrangedSubview:value];
    [topRow addArrangedSubview:r];
    UIStackView *v = [[UIStackView alloc] initWithArrangedSubviews:@[head, slider]];
    v.axis = UILayoutConstraintAxisVertical;
    v.spacing = 8;
    return [self cell:v];
}

- (UIView *)buttonCell:(UIButton *)b {
    return [self cell:b];
}

#pragma mark - the menu

// GitHub's "latest release" (the one marked Latest on the Releases page; drafts and pre-releases are
// skipped). The tag can be "1.4.3" or "v1.4.3".
static NSComparisonResult BPCompareVersions(NSString *a, NSString *b) {
    NSArray *x = [a componentsSeparatedByString:@"."], *y = [b componentsSeparatedByString:@"."];
    for (NSUInteger i = 0; i < MAX(x.count, y.count); i++) {
        int p = i < x.count ? [x[i] intValue] : 0, q = i < y.count ? [y[i] intValue] : 0;
        if (p != q) return p < q ? NSOrderedAscending : NSOrderedDescending;
    }
    return NSOrderedSame;
}

- (void)checkForUpdates {
    self.updateButton.hidden = NO;
    self.updateURL = nil;
    [self.updateButton setTitle:@"Checking GitHub\u2026" forState:UIControlStateNormal];
    [self.updateButton setTitleColor:Dim(0.55) forState:UIControlStateNormal];
    NSMutableURLRequest *r = [NSMutableURLRequest requestWithURL:[NSURL URLWithString:@"https://api.github.com/repos/NicholasBly/BowlingPlus/releases/latest"]
                                                     cachePolicy:NSURLRequestReloadIgnoringLocalCacheData timeoutInterval:15];
    [r setValue:@"application/vnd.github+json" forHTTPHeaderField:@"Accept"];
    [r setValue:[NSString stringWithFormat:@"BowlingPlus/%@", BF_VERSION] forHTTPHeaderField:@"User-Agent"];
    __weak BFMenu *weak = self;
    [[NSURLSession.sharedSession dataTaskWithRequest:r completionHandler:^(NSData *d, NSURLResponse *resp, NSError *e) {
        NSDictionary *j = d ? [NSJSONSerialization JSONObjectWithData:d options:0 error:nil] : nil;
        NSString *tag = [j isKindOfClass:[NSDictionary class]] && [j[@"tag_name"] isKindOfClass:[NSString class]] ? j[@"tag_name"] : nil;
        NSString *page = [j isKindOfClass:[NSDictionary class]] && [j[@"html_url"] isKindOfClass:[NSString class]] ? j[@"html_url"]
                         : @"https://github.com/NicholasBly/BowlingPlus/releases/latest";
        dispatch_async(dispatch_get_main_queue(), ^{
            BFMenu *m = weak;
            if (!m) return;
            NSString *latest = [tag stringByTrimmingCharactersInSet:[NSCharacterSet characterSetWithCharactersInString:@"vV "]];
            if (!latest.length) {
                [m.updateButton setTitle:@"Couldn't reach GitHub. Check your connection and try again." forState:UIControlStateNormal];
                [m.updateButton setTitleColor:Dim(0.55) forState:UIControlStateNormal];
            } else if (BPCompareVersions(latest, BF_VERSION) == NSOrderedDescending) {
                m.updateURL = page;
                [m.updateButton setTitle:[NSString stringWithFormat:@"BowlingPlus %@ is out (you have %@). Tap to download.", latest, BF_VERSION]
                                forState:UIControlStateNormal];
                [m.updateButton setTitleColor:Accent() forState:UIControlStateNormal];
            } else {
                [m.updateButton setTitle:[NSString stringWithFormat:@"You're up to date (%@).", BF_VERSION] forState:UIControlStateNormal];
                [m.updateButton setTitleColor:Dim(0.55) forState:UIControlStateNormal];
            }
        });
    }] resume];
}

- (void)openUpdate {
    if (self.updateURL) [[UIApplication sharedApplication] openURL:[NSURL URLWithString:self.updateURL] options:@{} completionHandler:nil];
}


// two lines so nothing can get cut off on a narrow screen:  logo  BowlingPlus  .  Donate   /   Check for updates
- (UIView *)footer {
    UIImageView *logo = [[UIImageView alloc] initWithImage:[UIImage imageWithData:[NSData dataWithBytes:kBPLogoPNG length:kBPLogoPNGLen] scale:3]];
    logo.contentMode = UIViewContentModeScaleAspectFit;
    [logo.widthAnchor constraintEqualToConstant:25].active = YES;
    [logo.heightAnchor constraintEqualToConstant:25].active = YES;
    UIButton *gh = [self linkButton:@"BowlingPlus" url:@"https://github.com/NicholasBly/BowlingPlus"];
    UIButton *donate = [self linkButton:@"\u2665 Donate" url:@"https://github.com/sponsors/NicholasBly"];
    UILabel *dot = [self label:@"\u00B7" size:15 weight:UIFontWeightBold color:Dim(0.35)];
    UIStackView *row1 = [self hstack:@[logo, gh, dot, donate] spacing:8];
    UIButton *updates = [self linkButton:@"Check for updates" url:nil];
    [updates addTarget:self action:@selector(checkForUpdates) forControlEvents:UIControlEventTouchUpInside];
    self.updateButton = [UIButton buttonWithType:UIButtonTypeSystem];       // what the check found (tap it to open the release)
    self.updateButton.titleLabel.font = BPFont(12, UIFontWeightSemibold);
    self.updateButton.titleLabel.numberOfLines = 0;
    self.updateButton.titleLabel.textAlignment = NSTextAlignmentCenter;
    self.updateButton.hidden = YES;
    [self.updateButton addTarget:self action:@selector(openUpdate) forControlEvents:UIControlEventTouchUpInside];
    UIStackView *col = [[UIStackView alloc] initWithArrangedSubviews:@[row1, updates, self.updateButton]];   // (the version line is in the header)
    col.axis = UILayoutConstraintAxisVertical;
    col.alignment = UIStackViewAlignmentCenter;
    col.spacing = 4;
    return col;
}

- (void)buildMenuIn:(UIView *)host {
    self.helpLabels = [NSMutableArray array];
    UIView *overlay = [[UIView alloc] initWithFrame:host.bounds];
    overlay.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    overlay.backgroundColor = [UIColor colorWithWhite:0 alpha:0.45];
    UITapGestureRecognizer *tap = [[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(overlayTapped:)];
    tap.cancelsTouchesInView = NO;
    [overlay addGestureRecognizer:tap];

    UIView *card = [self cardView];
    [overlay addSubview:card];
    self.card = card;

    UIScrollView *scroll = [UIScrollView new];
    scroll.translatesAutoresizingMaskIntoConstraints = NO;
    scroll.keyboardDismissMode = UIScrollViewKeyboardDismissModeOnDrag;
    scroll.layer.cornerRadius = 20;                  // the panel itself doesn't clip (its glow)
    [card addSubview:scroll];
    UIStackView *stack = [self vstack];
    stack.spacing = 12;
    [scroll addSubview:stack];

    // header: title, the (i) that shows every description, close
    UIButton *close = [UIButton buttonWithType:UIButtonTypeSystem];
    [close setTitle:@"\u2715" forState:UIControlStateNormal];
    close.titleLabel.font = [UIFont systemFontOfSize:15 weight:UIFontWeightBold];   // (Poppins has no \u2715)
    [close setTitleColor:UIColor.whiteColor forState:UIControlStateNormal];
    [close addTarget:self action:@selector(hideMenu) forControlEvents:UIControlEventTouchUpInside];
    close.backgroundColor = Dim(0.1);
    close.layer.cornerRadius = 17;
    [close.widthAnchor constraintEqualToConstant:34].active = YES;
    [close.heightAnchor constraintEqualToConstant:34].active = YES;
    self.helpButton = [UIButton buttonWithType:UIButtonTypeSystem];
    self.helpButton.layer.cornerRadius = 17;
    [self.helpButton.widthAnchor constraintEqualToConstant:34].active = YES;
    [self.helpButton.heightAnchor constraintEqualToConstant:34].active = YES;
    [self.helpButton addTarget:self action:@selector(helpToggled) forControlEvents:UIControlEventTouchUpInside];
    self.helpButton.accessibilityLabel = @"Show or hide the descriptions";
    [self syncHelpButton];
    UILabel *title = [self label:@"" size:24 weight:UIFontWeightSemibold color:UIColor.whiteColor];
    NSMutableAttributedString *tt = [[NSMutableAttributedString alloc] initWithString:@"\U0001F3B3 Bowling" attributes:@{ NSFontAttributeName: BPFont(26, UIFontWeightSemibold), NSForegroundColorAttributeName: UIColor.whiteColor }];
    NSShadow *glow = [NSShadow new];
    glow.shadowColor = [Accent() colorWithAlphaComponent:0.8];
    glow.shadowBlurRadius = 10;
    glow.shadowOffset = CGSizeZero;
    [tt appendAttributedString:[[NSAttributedString alloc] initWithString:@"Plus" attributes:@{ NSFontAttributeName: BPFont(26, UIFontWeightSemibold), NSForegroundColorAttributeName: Accent(), NSShadowAttributeName: glow }]];
    title.attributedText = tt;
    title.textAlignment = NSTextAlignmentCenter;
    title.numberOfLines = 1;
    title.adjustsFontSizeToFitWidth = YES;
    title.minimumScaleFactor = 0.6;
    [title setContentHuggingPriority:UILayoutPriorityDefaultLow forAxis:UILayoutConstraintAxisHorizontal];
    [self.helpButton setContentHuggingPriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];
    [close setContentHuggingPriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];
    [stack addArrangedSubview:[self hstack:@[self.helpButton, title, close] spacing:8]];   // (i) left, close right: the title in the middle
#ifndef BP_BUILD_C
#define BP_BUILD_C "local"
#endif
    UILabel *ver = [self label:[NSString stringWithFormat:@"v%@ (build %s) \u00B7 Shake again or tap outside to close", BF_VERSION, BP_BUILD_C] size:12 weight:UIFontWeightRegular color:Dim(0.6)];
    ver.textAlignment = NSTextAlignmentCenter;
    UIView *bar = [UIView new];                      // the short cyan bar under the title
    bar.backgroundColor = BPAccentDeep();
    bar.layer.cornerRadius = 1.5;
    bar.translatesAutoresizingMaskIntoConstraints = NO;
    UIView *barRow = [UIView new];
    [barRow addSubview:bar];
    [NSLayoutConstraint activateConstraints:@[
        [bar.widthAnchor constraintEqualToConstant:56], [bar.heightAnchor constraintEqualToConstant:3],
        [bar.centerXAnchor constraintEqualToAnchor:barRow.centerXAnchor], [bar.topAnchor constraintEqualToAnchor:barRow.topAnchor],
        [bar.bottomAnchor constraintEqualToAnchor:barRow.bottomAnchor],
    ]];
    UIStackView *verCol = [[UIStackView alloc] initWithArrangedSubviews:@[ver, barRow]];
    verCol.axis = UILayoutConstraintAxisVertical;
    verCol.spacing = 8;
    [stack addArrangedSubview:verCol];
    [stack setCustomSpacing:2 afterView:stack.arrangedSubviews[stack.arrangedSubviews.count - 2]];
    self.statusLabel = [self label:@"" size:13 weight:UIFontWeightMedium color:Accent()];
    [stack addArrangedSubview:self.statusLabel];
    self.resumeButton = [self button:@"Turn BowlingPlus back on" filled:YES small:NO action:@selector(resumeTapped)];
    [stack addArrangedSubview:self.resumeButton];

    // ---- tabs (1.7.8): Play, Oil, Look, Setup; each card belongs to one (card:tab:in:), the others hide
    self.tabCards = [NSMutableArray array];
    UISegmentedControl *tabs = [[UISegmentedControl alloc] initWithItems:@[ @"Play", @"Oil", @"Look", @"Setup" ]];
    UIImage *none = [UIImage new];
    for (NSNumber *st in @[ @(UIControlStateNormal), @(UIControlStateSelected), @(UIControlStateHighlighted) ])
        [tabs setBackgroundImage:none forState:st.unsignedIntegerValue barMetrics:UIBarMetricsDefault];
    [tabs setDividerImage:none forLeftSegmentState:UIControlStateNormal rightSegmentState:UIControlStateNormal barMetrics:UIBarMetricsDefault];
    [tabs setTitleTextAttributes:@{ NSForegroundColorAttributeName: Dim(0.75), NSFontAttributeName: BPFont(15, UIFontWeightMedium) } forState:UIControlStateNormal];
    [tabs setTitleTextAttributes:@{ NSForegroundColorAttributeName: Accent(), NSFontAttributeName: BPFont(15, UIFontWeightSemibold) } forState:UIControlStateSelected];
    tabs.translatesAutoresizingMaskIntoConstraints = NO;
    tabs.selectedSegmentIndex = gBF.menuTab >= 0 && gBF.menuTab <= 3 ? gBF.menuTab : 0;
    [tabs addTarget:self action:@selector(tabChanged:) forControlEvents:UIControlEventValueChanged];
    self.tabs = tabs;
    UIView *tabBox = [UIView new];
    [tabBox addSubview:tabs];
    self.tabLine = [UIView new];
    self.tabLine.backgroundColor = Accent();
    self.tabLine.layer.cornerRadius = 1;
    self.tabLine.translatesAutoresizingMaskIntoConstraints = NO;
    [tabBox addSubview:self.tabLine];
    [NSLayoutConstraint activateConstraints:@[
        [tabs.leadingAnchor constraintEqualToAnchor:tabBox.leadingAnchor], [tabs.trailingAnchor constraintEqualToAnchor:tabBox.trailingAnchor],
        [tabs.topAnchor constraintEqualToAnchor:tabBox.topAnchor], [tabs.heightAnchor constraintEqualToConstant:36],
        [self.tabLine.topAnchor constraintEqualToAnchor:tabs.bottomAnchor], [self.tabLine.heightAnchor constraintEqualToConstant:2],
        [self.tabLine.bottomAnchor constraintEqualToAnchor:tabBox.bottomAnchor],
        [self.tabLine.widthAnchor constraintEqualToAnchor:tabs.widthAnchor multiplier:0.22],
    ]];
    [self placeTabLine:tabs.selectedSegmentIndex];
    [stack addArrangedSubview:tabBox];

    // ---- Arsenal search (near the top so the keyboard never covers it)
    UITextField *f = [UITextField new];
    f.attributedPlaceholder = [[NSAttributedString alloc] initWithString:@"Ball name" attributes:@{ NSForegroundColorAttributeName: Dim(0.35) }];
    f.textColor = UIColor.whiteColor;
    f.backgroundColor = [UIColor colorWithWhite:0 alpha:0.3];
    f.layer.cornerRadius = 20;
    f.layer.borderWidth = 1;
    f.layer.borderColor = Dim(0.15).CGColor;
    f.font = BPFont(15, UIFontWeightRegular);
    f.leftView = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 14, 10)];
    f.leftViewMode = UITextFieldViewModeAlways;
    f.clearButtonMode = UITextFieldViewModeWhileEditing;
    f.returnKeyType = UIReturnKeySearch;
    f.autocorrectionType = UITextAutocorrectionTypeNo;
    f.autocapitalizationType = UITextAutocapitalizationTypeNone;
    f.keyboardAppearance = UIKeyboardAppearanceDark;
    f.delegate = self;
    [f.heightAnchor constraintEqualToConstant:40].active = YES;
    self.searchField = f;
    UIButton *go = [self button:@"Search" filled:YES small:NO action:@selector(searchTapped)];
    UIButton *clear = [self button:@"Clear" filled:NO small:NO action:@selector(clearTapped)];
    [f setContentHuggingPriority:UILayoutPriorityDefaultLow forAxis:UILayoutConstraintAxisHorizontal];
    [f setContentCompressionResistancePriority:UILayoutPriorityDefaultLow forAxis:UILayoutConstraintAxisHorizontal];
    for (UIButton *b in @[go, clear]) {
        [b setContentHuggingPriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];
        [b setContentCompressionResistancePriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];
    }
    self.arsenalLabel = [self label:@"" size:12 weight:UIFontWeightRegular color:Dim(0.55)];
    UIStackView *searchCell = [[UIStackView alloc] initWithArrangedSubviews:@[[self hstack:@[f, go, clear] spacing:8], self.arsenalLabel]];
    searchCell.axis = UILayoutConstraintAxisVertical;
    searchCell.spacing = 8;
    self.arsSortButton = [self button:@"" filled:NO small:YES action:@selector(arsSortTapped)];
    [self syncArsSortButton];
    self.hideStatsSwitch = [self switchOn:gBF.hideBallStats action:@selector(hideStatsChanged:)];
    [self card:[self group:@"Arsenal" icon:@"\U0001F50E" key:@"search" open:YES cells:@[[self cell:searchCell],
        [self cell:[self row:@"Arsenal order" help:@"The arsenal will be sorted by name or stat (power, hook, length, RPM, condition), high to low or low to high. Works with the search too." control:self.arsSortButton]],
        [self cell:[self row:@"Hide ball stats" help:@"Hides the ball's stats: the style name and the axis tilt, axis rotation and RPM arcs on the ball in your hand, and the stat arcs on the balls in the ball rack. The STATS button under the LOFT slider turns this on and off too. Looks only." control:self.hideStatsSwitch]]]] tab:0 in:stack];

    // ---- Custom balls (1.8.2): a maker's product page into a device-only ball (src/shared/CustomBalls.inc)
    UITextField *bf = [UITextField new];
    bf.attributedPlaceholder = [[NSAttributedString alloc] initWithString:@"Ball name or web link" attributes:@{ NSForegroundColorAttributeName: Dim(0.35) }];
    bf.textColor = UIColor.whiteColor;
    bf.backgroundColor = [UIColor colorWithWhite:0 alpha:0.3];
    bf.layer.cornerRadius = 20;
    bf.layer.borderWidth = 1;
    bf.layer.borderColor = Dim(0.15).CGColor;
    bf.font = BPFont(15, UIFontWeightRegular);
    bf.leftView = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 14, 10)];
    bf.leftViewMode = UITextFieldViewModeAlways;
    bf.clearButtonMode = UITextFieldViewModeWhileEditing;
    bf.returnKeyType = UIReturnKeyGo;
    bf.keyboardType = UIKeyboardTypeDefault;   // a name or a link
    bf.autocorrectionType = UITextAutocorrectionTypeNo;
    bf.autocapitalizationType = UITextAutocapitalizationTypeNone;
    bf.keyboardAppearance = UIKeyboardAppearanceDark;
    bf.delegate = self;
    [bf.heightAnchor constraintEqualToConstant:40].active = YES;
    [bf setContentHuggingPriority:UILayoutPriorityDefaultLow forAxis:UILayoutConstraintAxisHorizontal];
    [bf setContentCompressionResistancePriority:UILayoutPriorityDefaultLow forAxis:UILayoutConstraintAxisHorizontal];
    self.ballField = bf;
    UIButton *imp = [self button:@"Import" filled:YES small:NO action:@selector(importBallTapped)];
    [imp setContentHuggingPriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];
    [imp setContentCompressionResistancePriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];
    self.ballStatus = [self label:@"Find a ball by its maker, type its name, or paste the link to its page on its maker's site (Storm, Roto Grip, 900 Global, Hammer, Brunswick, DV8, Radical, Track, Ebonite, Motiv...). BowlingPlus reads its spec sheet, works out the Hook, Length and grit the game would give it, and makes its look from the photo (or Storm's 360\u00B0 view). The ball you pick takes one slot in your arsenal in Practice only, kept on this phone, never on the game's server." size:12 weight:UIFontWeightRegular color:Dim(0.55)];
    self.ballStatus.numberOfLines = 0;
    UIButton *findBall = [self button:@"\U0001F50E  Find a ball\u2026" filled:NO small:YES action:@selector(findBallTapped)];
    // Ready-made balls (checked, come out right): a dropdown of them
    self.ballPresets = [NSJSONSerialization JSONObjectWithData:[NS(BFBallPresetsJson()) dataUsingEncoding:NSUTF8StringEncoding] options:0 error:nil];
    if (![self.ballPresets isKindOfClass:[NSArray class]]) self.ballPresets = @[];
    UIButton *readyMade = [self button:@"Ready-made balls \u25BE" filled:NO small:YES action:@selector(readyMadeTapped)];
    UIStackView *findRow = [self hstack:@[findBall, readyMade, [UIView new]] spacing:6];
    self.ballRackLabel = [self label:@"" size:12 weight:UIFontWeightBold color:Accent()];
    self.ballRackLabel.numberOfLines = 0;
    self.ballRackLabel.hidden = YES;
    BFBallSpin *ballSpinView = [BFBallSpin new];
    ballSpinView.translatesAutoresizingMaskIntoConstraints = NO;
    [ballSpinView.heightAnchor constraintEqualToConstant:170].active = YES;
    self.ballSpin = ballSpinView;
    self.ballDetails = [self label:@"" size:12 weight:UIFontWeightRegular color:Dim(0.7)];
    self.ballDetails.numberOfLines = 0;
    self.ballPicStack = [[UIStackView alloc] init];   // the ball in use's buttons: two rows of two, then a hint
    self.ballPicStack.axis = UILayoutConstraintAxisVertical;
    self.ballPicStack.spacing = 6;
    self.ballPicStack.alignment = UIStackViewAlignmentLeading;
    self.ballListStack = [[UIStackView alloc] init];
    self.ballListStack.axis = UILayoutConstraintAxisVertical;
    self.ballListStack.spacing = 8;
    UIStackView *ballCell = [[UIStackView alloc] initWithArrangedSubviews:@[[self hstack:@[bf, imp] spacing:8], findRow, self.ballStatus, self.ballRackLabel,
                                                                             ballSpinView, self.ballDetails, self.ballPicStack, self.ballListStack]];
    ballCell.axis = UILayoutConstraintAxisVertical;
    ballCell.spacing = 8;
    self.realCoreSwitch = [self switchOn:gBF.realCore action:@selector(realCoreChanged:)];
    [self card:[self group:@"Custom balls" icon:@"\U0001F3B3" key:@"customBalls" open:YES cells:@[[self cell:ballCell],
        [self cell:[self row:@"Real core" help:@"Every ball whose real specs BowlingPlus knows (your custom balls and 107 of the game's Storm and Roto Grip balls) rolls with its real RG, differential and, for an asymmetric core, its intermediate differential. The game itself gives every ball the same core (RG 2.53, differential 0.04). Practice only." control:self.realCoreSwitch]]]] tab:0 in:stack];
    [self refreshBallList];

    // ---- Racks (2.0.1): sets of balls to swap onto the rack in Practice (src/shared/RackPresets.inc)
    self.rackStack = [[UIStackView alloc] init];
    self.rackStack.axis = UILayoutConstraintAxisVertical;
    self.rackStack.spacing = 8;
    [self card:[self group:@"Racks" icon:@"\U0001F504" key:@"racks" open:YES cells:@[[self cell:self.rackStack]]] tab:0 in:stack];
    [self refreshRacks];

    // ---- Practice fun
    self.speedLabel = [self label:@"" size:16 weight:UIFontWeightBold color:Accent()];
    UISlider *slider = [UISlider new];
    slider.minimumValue = 1;
    slider.maximumValue = BF_MAX_SPEED;
    slider.minimumTrackTintColor = Accent();
    [slider addTarget:self action:@selector(speedChanged:) forControlEvents:UIControlEventValueChanged];
    [slider addTarget:self action:@selector(speedDone:) forControlEvents:UIControlEventTouchUpInside | UIControlEventTouchUpOutside];
    self.speedSlider = slider;
    UIView *speedCell = [self sliderCell:@"Ball speed" value:self.speedLabel reset:@selector(speedReset) slider:slider
                                    help:@"Multiplies the ball's speed right after you let go of it. 1x to 5x."];

    self.spinLabel = [self label:@"" size:16 weight:UIFontWeightBold color:Accent()];
    self.spinLabel.userInteractionEnabled = YES;        // tap the number to type an exact rpm
    [self.spinLabel addGestureRecognizer:[[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(spinTyped)]];
    UISlider *spin = [UISlider new];
    spin.minimumValue = 0.5f;
    spin.maximumValue = BF_MAX_SPIN;
    spin.minimumTrackTintColor = Accent();
    [spin addTarget:self action:@selector(spinChanged:) forControlEvents:UIControlEventValueChanged];
    [spin addTarget:self action:@selector(speedDone:) forControlEvents:UIControlEventTouchUpInside | UIControlEventTouchUpOutside];
    self.spinSlider = spin;
    UIView *spinCell = [self sliderCell:@"Ball spin (RPM)" value:self.spinLabel reset:@selector(spinReset) slider:spin
                                   help:@"Multiplies your throw's spin right after release (the game caps it near 600 rpm). Tap the number to type the rpm you want a full-spin throw to have (100 to 10,200; 300 is a slow stroker, 450 a typical tweener), or a multiplier like 1.5x. 17x takes a 600 rpm throw to about 10,000. More revs also add grip on the lane, so the ball hooks more; fewer revs, less. Very fast spin can look slow or backwards on screen (like car wheels in videos)."];

    self.loftLabel = [self label:@"" size:16 weight:UIFontWeightBold color:Accent()];
    UISlider *loft = [UISlider new];
    loft.minimumValue = 0;
    loft.maximumValue = BF_MAX_LOFT;
    loft.minimumTrackTintColor = Accent();
    [loft addTarget:self action:@selector(loftChanged:) forControlEvents:UIControlEventValueChanged];
    [loft addTarget:self action:@selector(speedDone:) forControlEvents:UIControlEventTouchUpInside | UIControlEventTouchUpOutside];
    self.loftSlider = loft;
    UIView *loftCell = [self sliderCell:@"Loft" value:self.loftLabel reset:@selector(loftReset) slider:loft
                                   help:@"Throws the ball out over the lane: it comes down this many feet past where it leaves your hand. Off is the game's own release. While you hold the ball, the LOFT slider on the right of the screen sets it too (double-tap it for Off). Kept until you change it."];
    self.loftHudSwitch = [self switchOn:gBF.loftHud action:@selector(loftHudChanged:)];
    UIView *loftHudCell = [self cell:[self row:@"Quick bar" help:@"A bar on the right edge of the screen while you hold the ball in Practice, with the buttons you pick below: the LOFT slider, ball stats on or off, left or right hand, Re-oil now (fresh oil), Wipe ball (shows how oily your ball is; with Realistic oil) and Pick pins (for this shot). It hides the moment you start a throw, like the game's own buttons." control:self.loftHudSwitch]];
    self.loftSwipeSwitch = [self switchOn:gBF.loftSwipe action:@selector(loftSwipeChanged:)];
    UIView *loftSwipeCell = [self cell:[self row:@"Tuck it away" help:@"Keeps the quick bar slotted at the right edge: swipe in from the right edge, or tap the grip, to bring it out, and swipe it back to the right (or tap \u00BB) to put it away. It also goes away when you throw." control:self.loftSwipeSwitch]];
    self.backupSwitch = [self switchOn:BFLeftHand() == 1 action:@selector(backupChanged:)];
    UIView *backupCell = [self cell:[self row:@"Left-handed" help:@"The game's own left or right hand, the same switch as in its Settings: switch hands to throw the ball the other way (a backup ball). The game saves it, so it stays until you change it here, on the Quick bar's HAND button, or in the game's settings." control:self.backupSwitch]];
    self.spareSwitch = [self switchOn:gBF.spareMode action:@selector(spareChanged:)];
    self.autoSwitch = [self switchOn:gBF.spareAuto action:@selector(autoChanged:)];
    self.autoLabel = [self label:@"" size:12 weight:UIFontWeightSemibold color:Accent()];
    UIView *spareCell = [self cell:[self row:@"Spare shooting mode" help:@"Pick which pins stand at the start of every frame. Tip: you don't need this on to pick pins for one shot. Tap the pin layout (top right while holding your ball, or the little screen under the ball return in the overhead view) and the pin picker opens just for that shot. Scores in this mode are just for fun."
                                     control:self.spareSwitch]];
    UIStackView *autoStack = [[UIStackView alloc] initWithArrangedSubviews:@[[self row:@"Auto-rack" help:@"Sets up the same pins every frame without asking. Tip: pick your pins once and tap Auto in the pin picker." control:self.autoSwitch], self.autoLabel]];
    autoStack.axis = UILayoutConstraintAxisVertical;
    autoStack.spacing = 6;
    [self card:[self group:@"Practice fun" icon:@"\U0001F3AF" key:@"fun" open:YES
                                    cells:@[speedCell, spinCell, loftCell, backupCell, spareCell, [self cell:autoStack]]] tab:0 in:stack];

    // ---- Your shot (1.8.1)
    self.keepBoardSwitch = [self switchOn:gBF.keepBoard action:@selector(keepBoardChanged:)];
    self.camStillSwitch = [self switchOn:gBF.camStill action:@selector(camStillChanged:)];
    self.autoAdvanceSwitch = [self switchOn:gBF.autoAdvance action:@selector(autoAdvanceChanged:)];
    [self card:[self group:@"Your shot" icon:@"\U0001F45F" key:@"shot" open:YES cells:@[
        [self cell:[self row:@"Keep my board" help:@"Practice: Records and saves your board position at the starting location of the last shot, instead of at the foul line, preventing board drift over multiple shots." control:self.keepBoardSwitch]],
        [self cell:[self row:@"Camera stays at the line" help:@"When you let go, the camera stays where it is (behind the foul line) instead of following the ball down the lane." control:self.camStillSwitch]],
        [self cell:[self row:@"Skip the pinsetter" help:@"Skips the pinsetter animation after throwing a shot, bringing you right back to the ball return." control:self.autoAdvanceSwitch]],
    ]] tab:0 in:stack];

    // ---- Quick bar (1.7.8; the LOFT panel up to 1.7.7)
    NSMutableArray *qbRows = [NSMutableArray array], *qbSwitches = [NSMutableArray array];
    static const int kQbBits[6] = { BP_QB_LOFT, BP_QB_STATS, BP_QB_BACKUP, BP_QB_REOIL, BP_QB_WIPE, BP_QB_PINS };
    for (int i = 0; i < 6; i++) {
        UISwitch *sw = [self switchOn:(gBF.quickItems & kQbBits[i]) != 0 action:@selector(quickItemChanged:)];
        sw.tag = kQbBits[i];
        [qbSwitches addObject:sw];
        [qbRows addObject:[self row:@(BPQuickName(kQbBits[i])) help:nil control:sw]];
    }
    self.quickSwitches = qbSwitches;
    UILabel *qbHead = [self label:@"ON THE BAR (THINGS THAT WORK BEFORE A THROW)" size:11 weight:UIFontWeightBold color:Dim(0.5)];
    UIStackView *qbStack = [[UIStackView alloc] initWithArrangedSubviews:[@[qbHead] arrayByAddingObjectsFromArray:qbRows]];
    qbStack.axis = UILayoutConstraintAxisVertical;
    qbStack.spacing = 6;
    [self card:[self group:@"Quick bar" icon:@"\u26A1\uFE0F" key:@"quickbar" open:YES cells:@[loftHudCell, loftSwipeCell, [self cell:qbStack]]] tab:0 in:stack];

    // ---- Oil
    self.oilColorButton = [UIButton buttonWithType:UIButtonTypeCustom];
    self.oilColorButton.layer.cornerRadius = 15;
    self.oilColorButton.layer.borderWidth = 2;
    self.oilColorButton.layer.borderColor = [UIColor colorWithWhite:1 alpha:0.35].CGColor;
    [self.oilColorButton.widthAnchor constraintEqualToConstant:44].active = YES;
    [self.oilColorButton.heightAnchor constraintEqualToConstant:30].active = YES;
    [self.oilColorButton addTarget:self action:@selector(oilColorTapped) forControlEvents:UIControlEventTouchUpInside];
    self.oilThickSwitch = [self switchOn:gBF.oilThickness action:@selector(oilThickChanged:)];
    self.oilBreakSwitch = [self switchOn:gBF.oilBreakdown action:@selector(oilBreakChanged:)];
    self.oilInvisSwitch = [self switchOn:gBF.oilInvisible action:@selector(oilInvisChanged:)];
    self.oilMirrorSwitch = [self switchOn:gBF.oilMirrorFix action:@selector(oilMirrorChanged:)];
    self.oilLabel = [self label:@"" size:12 weight:UIFontWeightSemibold color:Accent()];
    UIStackView *libStack = [[UIStackView alloc] initWithArrangedSubviews:@[[self button:@"\U0001F6E2  Custom oil patterns" filled:NO small:NO action:@selector(oilLibraryTapped)], self.oilLabel]];
    libStack.axis = UILayoutConstraintAxisVertical;
    libStack.spacing = 8;
    [self card:[self group:@"Oil (practice)" icon:@"\U0001F6E2" key:@"oil" open:YES cells:@[
        [self cell:[self row:@"Oil color" help:@"Pick the color the lane shows oil in, or keep the game's." control:self.oilColorButton]],
        [self cell:[self row:@"Show oil thickness" help:@"Stronger shading by oil thickness (darker = more oil) instead of the game's look. Looks only, the ball feels the same." control:self.oilThickSwitch]],
        [self cell:[self row:@"Show oil breakdown" help:@"Redraws the lane oil after every shot so you can watch it break down over the game." control:self.oilBreakSwitch]],
        [self cell:[self row:@"Fix oil display side" help:@"Shows breakdown and carrydown on the side of the lane your ball actually went (the game's own display has them mirrored)." control:self.oilMirrorSwitch]],
        [self cell:libStack],
    ]] tab:1 in:stack];

    // ---- Realistic oil (1.7.7)
    self.oilRealSwitch = [self switchOn:gBF.oilReal action:@selector(oilRealChanged:)];
    self.keepOilSwitch = [self switchOn:gBF.keepOil action:@selector(keepOilChanged:)];
    self.oilRingsSwitch = [self switchOn:gBF.oilRings action:@selector(oilRingsChanged:)];
    self.wipeAutoSwitch = [self switchOn:gBF.wipeAuto action:@selector(wipeAutoChanged:)];
    self.oilWearButton = [self button:@"Real" filled:NO small:YES action:@selector(oilWearTapped)];
    self.oilBallLabel = [self label:@"" size:12 weight:UIFontWeightSemibold color:Accent()];
    self.oilBallLabel.numberOfLines = 0;
    UIStackView *ballStack = [[UIStackView alloc] initWithArrangedSubviews:@[
        [self row:@"Ball type" help:@"Each ball is reactive, urethane or plastic, like the real ball it's based on (BowlingPlus looked them up). Reactive soaks up the most oil, so the track dries fastest; urethane takes less and carries more down the lane; plastic barely takes any and pushes what it takes down the lane. Tap to change the ball in your hand." control:[self button:@"Change" filled:NO small:YES action:@selector(oilBallTapped)]],
        self.oilBallLabel]];
    ballStack.axis = UILayoutConstraintAxisVertical;
    ballStack.spacing = 6;
    [self card:[self group:@"Realistic oil (practice)" icon:@"\U0001F4A7" key:@"oilReal" open:YES cells:@[
        [self cell:[self row:@"Realistic oil" help:@"Your ball wears the oil like a real one: it picks oil up where it rolls and soaks it in, so over 3-4 games the track dries into your ball's curve (watch it with Show oil breakdown or Show oil thickness), and it carries oil down past the pattern. How fast depends on the ball's type (below), your speed (slower takes more) and your revs (more takes more, the RPM setting included). The game's own oil push is off while it's on. Practice only." control:self.oilRealSwitch]],
        [self cell:[self row:@"Wear speed" help:@"Real is the real thing (3-4 games to see the track dry). Faster is 2x, Fastest 4x, to see it in one game." control:self.oilWearButton]],
        [self cell:ballStack],
        [self cell:[self row:@"Don't re-oil" help:@"A new game keeps the lane as you left it, worn track and all, for as long as you like: even after closing the app. Fresh oil only when you pick a different pattern or tap Re-oil now. With invisible oil, the hidden pattern stays too. Practice only." control:self.keepOilSwitch]],
        [self cell:[self row:@"Re-oil the lane" help:@"Fresh oil now, for the pattern on the lane." control:[self button:@"Re-oil now" filled:NO small:YES action:@selector(reoilTapped)]]],
        [self cell:[self row:@"Oil rings on the ball" help:@"The oil your ball picks up stays on it in rings that follow its spin and flare, like the stripes on a real ball when it comes back, and an oily ball slides a little more until the oil soaks in or you wipe it. Needs Realistic oil." control:self.oilRingsSwitch]],
        [self cell:[self row:@"Wipe the ball" help:@"Wipes the oil off the ball in your hand, like a towel." control:[self button:@"Wipe" filled:NO small:YES action:@selector(wipeTapped)]]],
        [self cell:[self row:@"Wipe after every throw" help:@"Your ball comes back clean every time." control:self.wipeAutoSwitch]],
    ]] tab:1 in:stack];

    // ---- Game modes (1.7.2)
    self.noTapSwitch = [self switchOn:gBF.noTap9 action:@selector(noTapChanged:)];
    self.rampsSwitch = [self switchOn:gBF.rampsMode action:@selector(rampsChanged:)];
    self.rampsLabel = [self label:@"" size:12 weight:UIFontWeightSemibold color:Accent()];
    self.roRampsSwitch = [self switchOn:gBF.roRamps action:@selector(roKindChanged:)];
    self.roStoolsSwitch = [self switchOn:gBF.roStools action:@selector(roKindChanged:)];
    self.roGatesSwitch = [self switchOn:gBF.roGates action:@selector(roKindChanged:)];
    UIStackView *rampsStack = [[UIStackView alloc] initWithArrangedSubviews:@[
        [self row:@"Ramps & obstacles" help:@"Every frame gets a random lane: ramps you have to roll over (28 layouts), Brunswick pin barstools to miss (14) or gates to get through (14: one or two barriers across the lane). Miss the ramp, or hit a barstool or a gate (the ball bounces off into the gutter), and the shot scores 0. Pick which ones you get below. In the 10th frame a ramp may slide across the lane. Replays show the lane each shot was bowled on. Your best game in this mode is kept. Practice only. Tip: the \U0001F3B2 Mode button on the practice pattern screen picks a mode and starts the game again at frame 1." control:self.rampsSwitch],
        [self row:@"Ramps" help:nil control:self.roRampsSwitch],
        [self row:@"Barstools" help:nil control:self.roStoolsSwitch],
        [self row:@"Gates" help:nil control:self.roGatesSwitch],
        self.rampsLabel]];
    rampsStack.axis = UILayoutConstraintAxisVertical;
    rampsStack.spacing = 6;
    [self card:[self group:@"Game modes" icon:@"\U0001F3B2" key:@"modes" open:YES cells:@[
        [self cell:[self row:@"Invisible oil" help:@"Hides the oil and plays a random unlocked game pattern each game. Read the lane like the real thing." control:self.oilInvisSwitch]],
        [self cell:[self row:@"9-pin no-tap" help:@"9 or more on a full rack counts as a strike: when the first ball leaves one pin, BowlingPlus knocks it over before the game counts, so the game scores its own strike and moves to the next frame. Practice only." control:self.noTapSwitch]],
        [self cell:rampsStack],
    ]] tab:0 in:stack];

    // ---- Pin physics (1.7.0)
    self.pinPhysSwitch = [self switchOn:gBF.pinPhys action:@selector(pinPhysChanged:)];
    self.pinFricLabel = [self label:@"" size:16 weight:UIFontWeightBold color:Accent()];
    UISlider *fric = [UISlider new];
    fric.minimumValue = 0.10f;
    fric.maximumValue = 0.50f;
    fric.minimumTrackTintColor = Accent();
    [fric addTarget:self action:@selector(pinFricChanged:) forControlEvents:UIControlEventValueChanged];
    [fric addTarget:self action:@selector(speedDone:) forControlEvents:UIControlEventTouchUpInside | UIControlEventTouchUpOutside];
    self.pinFricSlider = fric;
    UIView *fricCell = [self sliderCell:@"Pin friction" value:self.pinFricLabel reset:@selector(pinFricReset) slider:fric
                                   help:@"How much the pins grip each other, the ball and the deck (the game multiplies it by what they touch). The game's own pins use 0.50 (sliding) / 0.30 (starting). In the model, lower friction knocks down fewer pins. Recommended (\u2605): 0.40, or 0.25 with Double physics rate. Tap Reset for it."];
    self.pinPhysStats = [self label:@"" size:12 weight:UIFontWeightSemibold color:Accent()];
    self.pinPhysStats.numberOfLines = 0;
    UIStackView *ppStack = [[UIStackView alloc] initWithArrangedSubviews:@[
        [self row:@"Realistic pin physics" help:@"Makes a pin react when another one touches it softly (the game keeps standing pins asleep, and a soft hit was thrown away), sets the pins' friction (below), and gives the ball continuous collision. Tested in a copy of the game's own physics (PhysX 4.1 with the game's pins, lane and materials) against the bowling congress's 30,360 robot throws at real pins, spot by spot: the game as it comes is about 24 points off real pins' strike rate, this about 22, and with Double physics rate about 17. Turning it on uses the recommended value. Practice only." control:self.pinPhysSwitch],
        self.pinPhysStats]];
    ppStack.axis = UILayoutConstraintAxisVertical;
    ppStack.spacing = 6;
    self.pinRateSwitch = [self switchOn:gBF.pinRate2x action:@selector(pinRateChanged:)];
    UIView *rateCell = [self cell:[self row:@"Double physics rate (experimental)" help:@"Runs the game's physics twice as often (every 3.75 ms instead of 7.5), so hits are worked out in smaller steps. In the model this brings the pins closest to real ones (see Realistic pin physics), and the 10 pin becomes the most common single pin left, as on real lanes. The recommended friction is 0.25 with it. Unity doesn't let apps change this, so BowlingPlus changes the engine's own setting, checks the game sees it, and checks every throw that the ball moves at its real speed; if not, it switches itself off. Practice only, with Realistic pin physics on." control:self.pinRateSwitch]];
    [self card:[self group:@"Pin physics" icon:@"\U0001F3B3" key:@"pinphys" open:YES cells:@[[self cell:ppStack], fricCell, rateCell]] tab:2 in:stack];

    // ---- Fixes
    self.skinSwitch = [self switchOn:gBF.textureFix action:@selector(skinChanged:)];
    self.ballLabel = [self label:@"" size:12 weight:UIFontWeightRegular color:Dim(0.5)];
    UIStackView *skinStack = [[UIStackView alloc] initWithArrangedSubviews:@[[self row:@"Match Up skins" help:@"Fixes the Match Up Pearl/BP missing/incorrect ball textures." control:self.skinSwitch], self.ballLabel]];
    skinStack.axis = UILayoutConstraintAxisVertical;
    skinStack.spacing = 6;
    self.unstickSwitch = [self switchOn:gBF.unstick action:@selector(unstickChanged:)];
    self.ipv4Switch = [self switchOn:gBF.gameIPv4 action:@selector(ipv4Changed:)];
    self.notchSwitch = [self switchOn:gBF.replayNotch action:@selector(notchChanged:)];
    self.ringerSwitch = [self switchOn:gBF.ringerOff action:@selector(ringerChanged:)];
    [self card:[self group:@"Fixes" icon:@"\U0001F6E0" key:@"fixes" open:YES cells:@[
        [self cell:skinStack],
        [self cell:[self row:@"Sound with the ringer off" help:@"Plays the game's sound while your iPhone is on silent. The volume buttons control it, and music from other apps keeps playing." control:self.ringerSwitch]],
        [self cell:[self row:@"Fix connection" help:@"If loading sits on \"connecting\" for 30 s, shows the game's gray offline button. A loading circle stuck for 30 s gets hidden so you can try again." control:self.unstickSwitch]],
        [self cell:[self row:@"Game server over IPv4" help:@"The game always picks IPv6 when some DNS servers offer it, but its servers don't answer on IPv6, so it hangs indefinitely. This forces IPv4 to fix an infinite loading screen bug." control:self.ipv4Switch]],
        [self cell:[self row:@"Replay scoreboard placement fix" help:@"During replays the scoreboard at the very top of the screen gets cut off on newer iPhones with a Dynamic Island or notch. This moves it down to see all of it. iPhones without a notch (iPhone 8, SE) are unaffected." control:self.notchSwitch]],
    ]] tab:3 in:stack];

    // ---- Pins & display
    self.fpsSwitch = [self switchOn:gBF.fps120 action:@selector(fpsChanged:)];
    self.fpsLabel = [self label:@"" size:12 weight:UIFontWeightRegular color:Dim(0.5)];
    UIStackView *fpsStack = [[UIStackView alloc] initWithArrangedSubviews:@[[self row:@"High frame rate" help:@"Runs menus and gameplay at your screen's top refresh rate (120 Hz on ProMotion iPhones and iPads): smoother, with faster touch response. The game normally uses 30 FPS menus / 60 FPS play. Uses more battery." control:self.fpsSwitch], self.fpsLabel]];
    fpsStack.axis = UILayoutConstraintAxisVertical;
    fpsStack.spacing = 6;
    self.pinImageSwitch = [self switchOn:gBF.pinImage action:@selector(pinImageChanged:)];
    self.pinImageLabel = [self label:@"" size:12 weight:UIFontWeightSemibold color:Accent()];
    UIStackView *pinStack = [[UIStackView alloc] initWithArrangedSubviews:@[
        [self row:@"Custom pins" help:@"Puts a picture on the pins (all lanes): Brunswick Max Crown is built in, and you can add your own. Choose pins shows each one turning in 3D first. Looks only." control:self.pinImageSwitch],
        [self button:@"\U0001F3B3  Choose pins\u2026" filled:NO small:YES action:@selector(pinLibraryTapped)], self.pinImageLabel]];
    pinStack.axis = UILayoutConstraintAxisVertical;
    pinStack.spacing = 8;
    self.bgSwitch = [self switchOn:gBF.bgImage action:@selector(bgChanged:)];
    self.bgLabel = [self label:@"" size:12 weight:UIFontWeightSemibold color:Accent()];
    UIStackView *bgStack = [[UIStackView alloc] initWithArrangedSubviews:@[
        [self row:@"Alley background" help:@"Puts your own picture behind the lanes instead of the room's (Orange Tenpin Bowl...): from Photos or Files, filled, fitted, stretched or tiled. Looks only." control:self.bgSwitch],
        [self button:@"\U0001F5BC  Choose picture\u2026" filled:NO small:YES action:@selector(bgTapped)], self.bgLabel]];
    bgStack.axis = UILayoutConstraintAxisVertical;
    bgStack.spacing = 8;
    [self card:[self group:@"Pins & display" icon:@"\U0001F3A8" key:@"look" open:YES cells:@[[self cell:fpsStack], [self cell:pinStack], [self cell:bgStack]]] tab:2 in:stack];

    // ---- Trajectory line (1.7.9)
    self.trajSwitch = [self switchOn:gBF.trajCustom action:@selector(trajChanged:)];
    self.trajFadeSwitch = [self switchOn:gBF.trajFade action:@selector(trajFadeChanged:)];
    NSMutableArray<UIButton *> *swatches = [NSMutableArray array];
    for (int i = 0; i < BP_TRAJ_COLORS; i++) {
        BPTrajRGB rgb = BPTrajColor(i);
        UIButton *b = [UIButton buttonWithType:UIButtonTypeCustom];
        b.tag = i;
        b.backgroundColor = [UIColor colorWithRed:rgb.r / 255.0 green:rgb.g / 255.0 blue:rgb.b / 255.0 alpha:1];
        b.layer.cornerRadius = 12;
        b.accessibilityLabel = @(BPTrajColorName(i));
        [b.widthAnchor constraintEqualToConstant:24].active = YES;      // 9 x 24 + 8 x 4 = 248 pt: fits an iPhone SE's card
        [b.heightAnchor constraintEqualToConstant:24].active = YES;
        [b addTarget:self action:@selector(trajColorTapped:) forControlEvents:UIControlEventTouchUpInside];
        [swatches addObject:b];
    }
    self.trajSwatches = swatches;
    UIStackView *swatchRow = [self hstack:swatches spacing:4];
    swatchRow.distribution = UIStackViewDistributionEqualSpacing;
    UIStackView *colorStack = [[UIStackView alloc] initWithArrangedSubviews:@[[self row:@"Color" help:@"The line's color (the game's own are purple and light blue)." control:nil], swatchRow]];
    colorStack.axis = UILayoutConstraintAxisVertical;
    colorStack.spacing = 8;
    UISlider *(^mkSlider)(float, float, SEL) = ^UISlider *(float lo, float hi, SEL changed) {
        UISlider *s = [UISlider new];
        s.minimumValue = lo;
        s.maximumValue = hi;
        s.minimumTrackTintColor = Accent();
        [s addTarget:self action:changed forControlEvents:UIControlEventValueChanged];
        [s addTarget:self action:@selector(speedDone:) forControlEvents:UIControlEventTouchUpInside | UIControlEventTouchUpOutside];
        return s;
    };
    self.trajAlphaSlider = mkSlider(0.1f, 1.0f, @selector(trajAlphaChanged:));
    self.trajWidthSlider = mkSlider(0.1f, 3.0f, @selector(trajWidthChanged:));
    self.trajLengthSlider = mkSlider(0.25f, 1.0f, @selector(trajLengthChanged:));
    self.trajAlphaLabel = [self label:@"" size:16 weight:UIFontWeightBold color:Accent()];
    self.trajWidthLabel = [self label:@"" size:16 weight:UIFontWeightBold color:Accent()];
    self.trajLengthLabel = [self label:@"" size:16 weight:UIFontWeightBold color:Accent()];
    [self card:[self group:@"Trajectory line" icon:@"\U0001F3AF" key:@"traj" open:YES cells:@[
        [self cell:[self row:@"Custom trajectory line" help:@"Draws the aim line the game shows before you throw your way: the color, how see-through and how wide it is, whether it fades toward the pins, and how far down the lane it goes (shorter, to aim at the arrows like a real bowler). Off: the game's own purple or light blue line. Looks only." control:self.trajSwitch]],
        [self cell:colorStack],
        [self sliderCell:@"Opacity" value:self.trajAlphaLabel reset:@selector(trajAlphaReset) slider:self.trajAlphaSlider help:@"100 % is solid; lower lets the lane show through."],
        [self sliderCell:@"Width" value:self.trajWidthLabel reset:@selector(trajWidthReset) slider:self.trajWidthSlider help:@"0.25x looks as wide as the game's own line; go up for a bolder line."],
        [self sliderCell:@"Length" value:self.trajLengthLabel reset:@selector(trajLengthReset) slider:self.trajLengthSlider help:@"How much of the line shows, from your release toward the pins."],
        [self cell:[self row:@"Fade toward the pins" help:@"The line gets fainter the farther it goes." control:self.trajFadeSwitch]],
    ]] tab:2 in:stack];
    [self syncTraj];

    // ---- Help & diagnostics (folded by default)
    self.debugButton = [self button:@"Copy debug info" filled:NO small:NO action:@selector(copyDebugTapped)];
    self.logButton = [self button:@"Copy log" filled:NO small:NO action:@selector(copyLogTapped)];
    self.netButton = [self button:@"Run connection test" filled:NO small:NO action:@selector(netTestTapped)];
    UIStackView *logRow = [self hstack:@[self.logButton, self.netButton] spacing:8];
    logRow.distribution = UIStackViewDistributionFillEqually;
    UILabel *dh = [self label:@"If something looks off, tap Copy debug info and paste it in a GitHub issue. The log records loading, the connection and network checks from the moment the game starts: run the connection test, wait ~20 s, then Copy log."
                         size:12 weight:UIFontWeightRegular color:Dim(0.6)];
    dh.hidden = !gBF.menuHelp;
    [self.helpLabels addObject:dh];
    UIStackView *diag = [[UIStackView alloc] initWithArrangedSubviews:@[self.debugButton, logRow, dh]];
    diag.axis = UILayoutConstraintAxisVertical;
    diag.spacing = 8;
    [self card:[self group:@"Help & diagnostics" icon:@"\U0001FA7A" key:@"help" open:NO cells:@[[self cell:diag]]] tab:3 in:stack];

    // ---- Menu button (an alternative/addition to shaking)
    self.menuButtonSwitch = [self switchOn:gBF.menuButton action:@selector(menuButtonChanged:)];
    [self card:[self group:@"Menu button" icon:@"\U0001F518" key:@"menubtn" open:NO cells:@[
        [self cell:[self row:@"On-screen menu button" help:@"An on-screen button you can tap to open the menu. Press, hold, and drag it to move it; it remembers where you put it. Shake keeps working too." control:self.menuButtonSwitch]]
    ]] tab:3 in:stack];

    // ---- Back up my data
    UIButton *backup = [self button:@"\U0001F4E6  Back up my data" filled:YES small:NO action:@selector(backupTapped)];
    UILabel *bh = [self label:@"Saves everything the game keeps on this device - settings, save data, and cached Facebook login state - to one file you can keep in Files, AirDrop or email. A safety net if the game or its Facebook login ever stop working. Doesn't include anything from the game's servers."
                         size:12 weight:UIFontWeightRegular color:Dim(0.6)];
    bh.hidden = !gBF.menuHelp;
    [self.helpLabels addObject:bh];
    UIStackView *backupStack = [[UIStackView alloc] initWithArrangedSubviews:@[backup, bh]];
    backupStack.axis = UILayoutConstraintAxisVertical;
    backupStack.spacing = 8;
    [self card:[self group:@"Backup" icon:@"\U0001F4BE" key:@"backup" open:NO cells:@[[self cell:backupStack]]] tab:3 in:stack];

    [stack addArrangedSubview:[self footer]];

    CGFloat width = MIN(380, host.bounds.size.width - 24);
    self.cardCenterY = [card.centerYAnchor constraintEqualToAnchor:overlay.centerYAnchor];
    NSLayoutConstraint *fit = [scroll.heightAnchor constraintEqualToAnchor:stack.heightAnchor];
    fit.priority = UILayoutPriorityDefaultLow;
    [NSLayoutConstraint activateConstraints:@[
        [card.centerXAnchor constraintEqualToAnchor:overlay.centerXAnchor],
        self.cardCenterY,
        [card.widthAnchor constraintEqualToConstant:width],
        [card.heightAnchor constraintLessThanOrEqualToAnchor:overlay.safeAreaLayoutGuide.heightAnchor constant:-20],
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
    self.menuOverlay = overlay;
}

- (BOOL)menuVisible { return self.menuShowing; }

- (void)showMenu {
    UIWindow *w = HostWindow();
    if (!w) return;
    if (!self.menuOverlay) [self buildMenuIn:w];
    self.menuShowing = YES;
    self.menuOverlay.frame = w.bounds;
    [w addSubview:self.menuOverlay];
    [w bringSubviewToFront:self.menuOverlay];
    BFMenuButtonRefresh();   // hide the floating button while the menu itself is open
    [self syncControls];
    [self refresh];
    [self refreshBallList];   // (2.0.3: the ball in your hand now, not when the menu was last built; seen on a device)
    [self refreshRacks];
    self.menuOverlay.alpha = 0;
    [UIView animateWithDuration:0.18 animations:^{ self.menuOverlay.alpha = 1; }];
    [self.refreshTimer invalidate];
    self.refreshTimer = [NSTimer scheduledTimerWithTimeInterval:0.5 target:self selector:@selector(refresh) userInfo:nil repeats:YES];
}

- (void)hideMenu {
    if (!self.menuShowing) return;
    self.menuShowing = NO;
    [self.refreshTimer invalidate];
    self.refreshTimer = nil;
    [self.searchField resignFirstResponder];
    UIView *o = self.menuOverlay;
    [UIView animateWithDuration:0.15 animations:^{ o.alpha = 0; } completion:^(BOOL finished) {
        if (!self.menuShowing) [o removeFromSuperview];
    }];
    BFMenuButtonRefresh();   // bring the floating button back, if it's turned on
}

- (void)overlayTapped:(UITapGestureRecognizer *)g {
    CGPoint p = [g locationInView:self.card];
    if (![self.card pointInside:p withEvent:nil]) [self hideMenu];
}

- (void)keyboardChanged:(NSNotification *)n {
    UIView *o = self.menuOverlay;
    if (!self.menuShowing || !o.window) return;
    CGRect kb = [o convertRect:[n.userInfo[UIKeyboardFrameEndUserInfoKey] CGRectValue] fromView:nil];
    CGFloat overlap = MAX(0, CGRectGetMaxY(o.bounds) - CGRectGetMinY(kb));
    self.cardCenterY.constant = -overlap / 2.0;
    [UIView animateWithDuration:0.25 animations:^{ [o layoutIfNeeded]; }];
}

- (void)keyboardHidden:(NSNotification *)n {
    self.cardCenterY.constant = 0;
    [UIView animateWithDuration:0.25 animations:^{ [self.menuOverlay layoutIfNeeded]; }];
}

- (void)skinChanged:(UISwitch *)s  { gBF.textureFix = s.on; BFSaveConfig(); }
static float RecommendedPinFric(void) { return gBF.pinRate2x ? 0.25f : 0.40f; }   // see Game.mm PinFriction()
- (void)pinPhysChanged:(UISwitch *)s {
    gBF.pinPhys = s.on;
    if (s.on) gBF.pinFric = 0;                     // turning it on uses the recommended value (0 = recommended)
    BFSaveConfig();
    [self syncControls];
    [self refresh];
}
- (void)pinRateChanged:(UISwitch *)s {
    gBF.pinRate2x = s.on;
    if (s.on && !gBF.pinPhys) { gBF.pinPhys = YES; gBF.pinFric = 0; }   // it needs realistic pin physics
    BFSaveConfig();
    [self syncControls];                           // the recommended friction follows this switch
    [self refresh];
}
- (void)pinFricChanged:(UISlider *)s {          // 0.10 ... 0.50 in 0.01 steps
    gBF.pinFric = roundf(s.value * 100.0f) / 100.0f;
    [self updatePinFricLabel];
}
- (void)pinFricReset {
    gBF.pinFric = 0;                               // 0: the recommended value, which follows Double physics rate
    self.pinFricSlider.value = RecommendedPinFric();
    [self updatePinFricLabel];
    BFSaveConfig();
}
- (void)updatePinFricLabel {
    BOOL rec = !(gBF.pinFric >= 0.05f);
    float f = rec ? RecommendedPinFric() : gBF.pinFric;
    self.pinFricLabel.text = rec ? [NSString stringWithFormat:@"%.2f \u2605", f] : [NSString stringWithFormat:@"%.2f", f];
}
static NSString *const kArsKeys[7] = { @"Original", @"Name", @"Power", @"Hook", @"Length", @"RPM", @"Condition" };
- (void)syncArsSortButton {
    int k = gBF.arsSort >= 0 && gBF.arsSort < 7 ? gBF.arsSort : 0;
    NSString *dir = k == 0 ? @"" : k == 1 ? (gBF.arsDesc ? @" Z\u2192A" : @" A\u2192Z") : (gBF.arsDesc ? @" \u2193" : @" \u2191");
    [self.arsSortButton setTitle:[NSString stringWithFormat:@"%@%@ \u25BE", kArsKeys[k], dir] forState:UIControlStateNormal];
}
- (void)arsSortTapped {                         // our own panel: iOS pop-up menus don't open inside the game
    NSMutableArray<NSString *> *titles = [NSMutableArray array];
    NSMutableArray<NSArray *> *opts = [NSMutableArray array];   // @[key, desc]
    [titles addObject:@"Original"]; [opts addObject:@[@0, @NO]];
    [titles addObject:@"Name A\u2192Z"]; [opts addObject:@[@1, @NO]];
    [titles addObject:@"Name Z\u2192A"]; [opts addObject:@[@1, @YES]];
    for (int key = 2; key < 7; key++) {
        [titles addObject:[NSString stringWithFormat:@"%@: high to low", kArsKeys[key]]]; [opts addObject:@[@(key), @YES]];
        [titles addObject:[NSString stringWithFormat:@"%@: low to high", kArsKeys[key]]]; [opts addObject:@[@(key), @NO]];
    }
    NSInteger cur = 0;
    for (NSInteger i = 0; i < (NSInteger)opts.count; i++)
        if ([opts[i][0] intValue] == gBF.arsSort && (gBF.arsSort == 0 || [opts[i][1] boolValue] == gBF.arsDesc)) cur = i;
    __weak BFMenu *weak = self;
    BFShowChoices(@"Sort the Arsenal by", @"Every time you open the Arsenal.", titles, cur, ^(NSInteger i) {
        gBF.arsSort = [opts[i][0] intValue];
        gBF.arsDesc = [opts[i][1] boolValue];
        BFSaveConfig();
        [weak syncArsSortButton];
    });
}
- (void)hideStatsChanged:(UISwitch *)s { gBF.hideBallStats = s.on; BFSaveConfig(); }
- (void)loftHudChanged:(UISwitch *)s { gBF.loftHud = s.on; BFSaveConfig(); }
- (void)loftSwipeChanged:(UISwitch *)s { gBF.loftSwipe = s.on; BFSaveConfig(); }
- (void)backupChanged:(UISwitch *)s { BFRequestLeftHand(s.on ? 1 : 0); }   // the game's own setting (saved by the game)
- (void)rampsChanged:(UISwitch *)s { gBF.rampsMode = s.on; BFSaveConfig(); [self syncControls]; }
- (void)roKindChanged:(UISwitch *)s {             // ramps / barstools / gates: at least one stays on
    if (!self.roRampsSwitch.on && !self.roStoolsSwitch.on && !self.roGatesSwitch.on) { [s setOn:YES animated:YES]; return; }
    gBF.roRamps = self.roRampsSwitch.on; gBF.roStools = self.roStoolsSwitch.on; gBF.roGates = self.roGatesSwitch.on;
    BFSaveConfig();
}
- (void)loftChanged:(UISlider *)s {            // 0 ... BF_MAX_LOFT ft in half-foot steps
    gBF.loftFt = roundf(s.value * 2) / 2;
    [self updateLoftLabel];
}
- (void)loftReset { gBF.loftFt = 0; self.loftSlider.value = 0; [self updateLoftLabel]; BFSaveConfig(); }
- (void)updateLoftLabel { self.loftLabel.text = gBF.loftFt < 0.25f ? @"Off" : [NSString stringWithFormat:@"%g ft", gBF.loftFt]; }
- (void)unstickChanged:(UISwitch *)s { gBF.unstick = s.on; BFSaveConfig(); }
- (void)ipv4Changed:(UISwitch *)s  { gBF.gameIPv4 = s.on; BFSaveConfig(); }
- (void)menuButtonChanged:(UISwitch *)s { gBF.menuButton = s.on; BFSaveConfig(); BFMenuButtonRefresh(); }
- (void)ringerChanged:(UISwitch *)s { gBF.ringerOff = s.on; BFSaveConfig(); BFRingerApply(); }
- (void)fpsChanged:(UISwitch *)s   { gBF.fps120 = s.on; BFSaveConfig(); [self refresh]; }
- (void)spareChanged:(UISwitch *)s { gBF.spareMode = s.on; BFSaveConfig(); [self refresh]; }
- (void)oilMirrorChanged:(UISwitch *)s { gBF.oilMirrorFix = s.on; BFSaveConfig(); }
- (void)oilBreakChanged:(UISwitch *)s  { gBF.oilBreakdown = s.on; BFSaveConfig(); }
- (void)oilThickChanged:(UISwitch *)s  { gBF.oilThickness = s.on; BFSaveConfig(); }
- (void)pinImageChanged:(UISwitch *)s {
    if (s.on) {
        BFPinUseLast();
        if (!gBF.pinImage) { [self pinLibraryTapped]; return; }   // nothing chosen yet: open the library
    } else {
        gBF.pinImage = NO;
        BFSaveConfig();
    }
    [self refresh];
}
- (void)pinLibraryTapped { [self hideMenu]; BFPinShowLibrary(); }
- (void)bgTapped { [self hideMenu]; BFBgShowSheet(); }
- (void)bgChanged:(UISwitch *)s {
    if (s.on && ![[NSFileManager defaultManager] fileExistsAtPath:NS(BFBgImagePath())]) { s.on = NO; [self bgTapped]; return; }   // nothing picked yet
    gBF.bgImage = s.on;
    BFSaveConfig();
    [self refresh];
}
- (void)oilColorTapped { [self hideMenu]; BFOilShowColorPicker(); }
- (void)noTapChanged:(UISwitch *)s { gBF.noTap9 = s.on; BFSaveConfig(); }
- (void)notchChanged:(UISwitch *)s { gBF.replayNotch = s.on; BFSaveConfig(); }
- (void)keepBoardChanged:(UISwitch *)s { gBF.keepBoard = s.on; BFSaveConfig(); }
- (void)camStillChanged:(UISwitch *)s { gBF.camStill = s.on; BFSaveConfig(); }
- (void)autoAdvanceChanged:(UISwitch *)s { gBF.autoAdvance = s.on; BFSaveConfig(); }
- (void)trajChanged:(UISwitch *)s { gBF.trajCustom = s.on; BFSaveConfig(); }
- (void)trajFadeChanged:(UISwitch *)s { gBF.trajFade = s.on; BFSaveConfig(); }
- (void)trajColorTapped:(UIButton *)b {
    gBF.trajColor = (int)b.tag;
    if (!gBF.trajCustom) { gBF.trajCustom = true; self.trajSwitch.on = YES; }   // picking a color means you want it
    BFSaveConfig();
    [self syncTraj];
}
- (void)trajAlphaChanged:(UISlider *)s { gBF.trajAlpha = roundf(s.value * 20) / 20; [self syncTraj]; }        // 5 % steps
- (void)trajWidthChanged:(UISlider *)s { gBF.trajWidth = roundf(s.value * 20) / 20; [self syncTraj]; }        // 0.05x steps
- (void)trajLengthChanged:(UISlider *)s { gBF.trajLength = roundf(s.value * 20) / 20; [self syncTraj]; }      // 5 % steps
- (void)trajAlphaReset { gBF.trajAlpha = 0.85f; BFSaveConfig(); [self syncTraj]; }
- (void)trajWidthReset { gBF.trajWidth = BP_TRAJ_WIDTH_DEFAULT; BFSaveConfig(); [self syncTraj]; }
- (void)trajLengthReset { gBF.trajLength = 1; BFSaveConfig(); [self syncTraj]; }
// The trajectory card's switches, sliders (unless one is being dragged), values and the picked color's ring.
- (void)syncTraj {
    self.trajSwitch.on = gBF.trajCustom;
    self.trajFadeSwitch.on = gBF.trajFade;
    self.notchSwitch.on = gBF.replayNotch;
    self.keepBoardSwitch.on = gBF.keepBoard;
    self.camStillSwitch.on = gBF.camStill;
    self.autoAdvanceSwitch.on = gBF.autoAdvance;
    if (!self.trajAlphaSlider.isTracking) self.trajAlphaSlider.value = gBF.trajAlpha;
    if (!self.trajWidthSlider.isTracking) self.trajWidthSlider.value = gBF.trajWidth;
    if (!self.trajLengthSlider.isTracking) self.trajLengthSlider.value = gBF.trajLength;
    self.trajAlphaLabel.text = [NSString stringWithFormat:@"%d %%", (int)lroundf(gBF.trajAlpha * 100)];
    self.trajWidthLabel.text = [NSString stringWithFormat:@"%.2fx", gBF.trajWidth];
    self.trajLengthLabel.text = [NSString stringWithFormat:@"%d %%", (int)lroundf(gBF.trajLength * 100)];
    for (UIButton *b in self.trajSwatches) {
        BOOL on = (int)b.tag == gBF.trajColor;
        b.layer.borderWidth = on ? 3 : 1;
        b.layer.borderColor = (on ? [UIColor whiteColor] : [UIColor colorWithWhite:1 alpha:0.25]).CGColor;
    }
}
- (void)oilInvisChanged:(UISwitch *)s  { gBF.oilInvisible = s.on; BFSaveConfig(); [self refresh]; }
// A card in one of the tabs (0 Play, 1 Oil, 2 Look, 3 Setup): added to the stack, shown only on its tab.
- (void)card:(UIView *)card tab:(int)tab in:(UIStackView *)stack {
    card.tag = 1000 + tab;
    [self.tabCards addObject:card];
    [stack addArrangedSubview:card];
    card.hidden = tab != (self.tabs ? (int)self.tabs.selectedSegmentIndex : 0);
}
- (void)showTab:(int)tab {
    for (UIView *c in self.tabCards) c.hidden = (int)c.tag - 1000 != tab;
    [self.searchField resignFirstResponder];
}
// the cyan line sits under tab i of 4 (its centre at (2i + 1) / 8 of the row)
- (void)placeTabLine:(NSInteger)i {
    if (!self.tabLine || !self.tabs) return;
    self.tabLineX.active = NO;
    self.tabLineX = [NSLayoutConstraint constraintWithItem:self.tabLine attribute:NSLayoutAttributeCenterX relatedBy:NSLayoutRelationEqual
                                                    toItem:self.tabs attribute:NSLayoutAttributeTrailing multiplier:(2 * MAX(0, i) + 1) / 8.0 constant:0];
    self.tabLineX.active = YES;
}
- (void)tabChanged:(UISegmentedControl *)seg {
    [self placeTabLine:seg.selectedSegmentIndex];
    [UIView animateWithDuration:0.2 animations:^{ [self.tabLine.superview layoutIfNeeded]; }];
    gBF.menuTab = (int)seg.selectedSegmentIndex;
    BFSaveConfig();
    [self showTab:gBF.menuTab];
}
- (void)quickItemChanged:(UISwitch *)s {
    gBF.quickItems = s.on ? (gBF.quickItems | (int)s.tag) : (gBF.quickItems & ~(int)s.tag);
    BFSaveConfig();
}
- (void)oilRealChanged:(UISwitch *)s { gBF.oilReal = s.on; BFSaveConfig(); [self refresh]; }
- (void)keepOilChanged:(UISwitch *)s { gBF.keepOil = s.on; BFSaveConfig(); }
- (void)oilRingsChanged:(UISwitch *)s { gBF.oilRings = s.on; BFSaveConfig(); }
- (void)wipeAutoChanged:(UISwitch *)s { gBF.wipeAuto = s.on; BFSaveConfig(); }
- (void)reoilTapped { BFReoilNow(); }
- (void)wipeTapped { BFWipeBall(); }
- (void)syncOilWearButton {
    static NSString *const kWear[3] = { @"Real", @"Faster (2x)", @"Fastest (4x)" };
    [self.oilWearButton setTitle:kWear[gBF.oilWearX >= 0 && gBF.oilWearX <= 2 ? gBF.oilWearX : 0] forState:UIControlStateNormal];
}
- (void)oilWearTapped {
    BFShowChoices(@"Wear speed", @"How fast your ball wears the oil", @[ @"Real", @"Faster (2x)", @"Fastest (4x)" ], gBF.oilWearX, ^(NSInteger i) {
        gBF.oilWearX = (int)i;
        BFSaveConfig();
        [self syncOilWearButton];
    });
}
- (void)oilBallTapped {
    BFShowChoices(@"Ball type", @"For the ball in your hand", @[ @"From its spec sheet", @"Reactive", @"Urethane", @"Plastic" ], -1, ^(NSInteger i) {
        BFOilBallCoverSet((int)i - 1);
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(0.6 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{ [self refresh]; });
    });
}
- (void)oilLibraryTapped { [self hideMenu]; BFOilShowLibrary(); }
- (void)autoChanged:(UISwitch *)s  { gBF.spareAuto = s.on; BFSaveConfig(); [self refresh]; }

- (void)copyLogTapped {
    [UIPasteboard generalPasteboard].string = [NSString stringWithFormat:@"%@\n%@", NS(BFDebugInfo()), BFLogText()];
    [self.logButton setTitle:@"Copied!" forState:UIControlStateNormal];
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(2.5 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
        [self.logButton setTitle:@"Copy log" forState:UIControlStateNormal];
    });
}

- (void)netTestTapped {
    BFNetTest();
    [self.netButton setTitle:@"Testing (~20 s)..." forState:UIControlStateNormal];
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(20 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
        [self.netButton setTitle:@"Run connection test" forState:UIControlStateNormal];
    });
}

- (void)copyDebugTapped {
    [UIPasteboard generalPasteboard].string = NS(BFDebugInfo());
    [self.debugButton setTitle:@"Copied! Paste it in your message" forState:UIControlStateNormal];
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(2.5 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
        [self.debugButton setTitle:@"Copy debug info" forState:UIControlStateNormal];
    });
}

- (void)backupTapped {
    NSString *path = BFWriteBackup();
    if (!path) {
        BFConfirm(@"Backup failed", @"Couldn't write the backup file.", nil, nil);
        return;
    }
    NSURL *url = [NSURL fileURLWithPath:path];
    UIActivityViewController *avc = [[UIActivityViewController alloc] initWithActivityItems:@[url] applicationActivities:nil];
    UIViewController *top = TopController();
    avc.popoverPresentationController.sourceView = top.view;    // iPad: anchor the share sheet
    avc.popoverPresentationController.sourceRect = CGRectMake(top.view.bounds.size.width / 2, top.view.bounds.size.height / 2, 1, 1);
    [top presentViewController:avc animated:YES completion:nil];
}

- (void)speedChanged:(UISlider *)s {           // 1.0x ... 5.0x in 0.1 steps
    float m = roundf(s.value * 10.0f) / 10.0f;
    gBF.speedMult = fminf(fmaxf(m, 1.0f), BF_MAX_SPEED);
    [self updateSpeedLabel];
}
- (void)speedDone:(UISlider *)s { BFSaveConfig(); }
- (void)speedReset {
    gBF.speedMult = 1.0f;
    self.speedSlider.value = 1;
    [self updateSpeedLabel];
    BFSaveConfig();
}
- (void)spinChanged:(UISlider *)s {            // 0.5x ... 17x in 0.5 steps (typed values can sit between, see spinTyped)
    float m = roundf(s.value * 2.0f) / 2.0f;
    gBF.spinMult = fminf(fmaxf(m, 0.5f), BF_MAX_SPIN);
    [self updateSpeedLabel];
}
// Tap the spin number: type the rpm a full-spin throw should have, or a multiplier (src/SpinInput.h reads it).
- (void)spinTyped {
    __weak BFMenu *weak = self;
    BFAskText(@"Ball spin", @"The rpm for a full-spin throw (the game's max is 600). Or a multiplier like 1.5x. 100 to 10,200 rpm.",
              @"e.g. 450", [NSString stringWithFormat:@"%d", BPSpinRpm(gBF.spinMult)], @"Set", ^(NSString *text) {
        BFMenu *me = weak;
        float m = 0;
        if (!me || !BPSpinFromText(text.UTF8String, &m)) return;   // not a number: nothing changes
        gBF.spinMult = m;
        me.spinSlider.value = fminf(fmaxf(m, 0.5f), BF_MAX_SPIN);
        [me updateSpeedLabel];
        BFSaveConfig();
        BFLog(@"ball spin typed: %.3fx (%d rpm)", m, BPSpinRpm(m));
    });
}
- (void)spinReset {
    gBF.spinMult = 1.0f;
    self.spinSlider.value = 1;
    [self updateSpeedLabel];
    BFSaveConfig();
}
- (void)updateSpeedLabel {
    self.spinLabel.text = [NSString stringWithUTF8String:BPSpinLabel(gBF.spinMult).c_str()];
    float m = gBF.speedMult;
    self.speedLabel.text = [NSString stringWithFormat:@"%.1fx", m];
}

- (void)searchTapped {
    [self.searchField resignFirstResponder];
    BFSetArsenalQuery(StrOf(self.searchField.text));
    [self hideMenu];
}
- (void)clearTapped {
    self.searchField.text = @"";
    [self.searchField resignFirstResponder];
    BFSetArsenalQuery(Str());
    [self refresh];
}
- (BOOL)textFieldShouldReturn:(UITextField *)textField {
    if (textField == self.ballField) [self importBallTapped];
    else [self searchTapped];
    return YES;
}

- (void)realCoreChanged:(UISwitch *)s { gBF.realCore = s.on; BFSaveConfig(); }

// A GET, tried again after a pause when the site says it's busy (429 / 5xx: Shopify stores do that to quick requests).
- (void)ballFetch:(NSURL *)u tries:(int)tries done:(void (^)(NSData *, NSInteger))done {
    NSMutableURLRequest *r = [NSMutableURLRequest requestWithURL:u cachePolicy:NSURLRequestReloadIgnoringLocalCacheData timeoutInterval:30];
    [r setValue:@"Mozilla/5.0 (iPhone; CPU iPhone OS 18_0 like Mac OS X) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/18.0 Mobile/15E148 Safari/604.1" forHTTPHeaderField:@"User-Agent"];
    __weak BFMenu *weak = self;
    [[NSURLSession.sharedSession dataTaskWithRequest:r completionHandler:^(NSData *d, NSURLResponse *resp, NSError *e) {
        NSInteger code = [resp isKindOfClass:[NSHTTPURLResponse class]] ? ((NSHTTPURLResponse *)resp).statusCode : 0;
        if ((code == 429 || code >= 500) && tries > 1) {
            dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t)(1.5 * (5 - tries) * NSEC_PER_SEC)), dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
                [weak ballFetch:u tries:tries - 1 done:done];
            });
            return;
        }
        done(code == 200 ? d : nil, code);
    }] resume];
}

// The same GET, waited for (the import runs on a background queue, never the session's own).
- (NSData *)ballFetchSync:(NSURL *)u code:(NSInteger *)code {
    __block NSData *out = nil;
    __block NSInteger c = 0;
    dispatch_semaphore_t sem = dispatch_semaphore_create(0);
    [self ballFetch:u tries:4 done:^(NSData *d, NSInteger cc) { out = d; c = cc; dispatch_semaphore_signal(sem); }];
    dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, (int64_t)(120 * NSEC_PER_SEC)));
    if (code) *code = c;
    return out;
}

// A JSON POST, waited for: a Storm-family store's product search (every weight's RG). nil unless it answers 200.
- (NSData *)ballPostSync:(NSURL *)u json:(NSString *)json {
    NSMutableURLRequest *r = [NSMutableURLRequest requestWithURL:u cachePolicy:NSURLRequestReloadIgnoringLocalCacheData timeoutInterval:30];
    r.HTTPMethod = @"POST";
    r.HTTPBody = [json dataUsingEncoding:NSUTF8StringEncoding];
    [r setValue:@"application/json" forHTTPHeaderField:@"Content-Type"];
    [r setValue:@"XMLHttpRequest" forHTTPHeaderField:@"X-Requested-With"];
    [r setValue:@"Mozilla/5.0 (iPhone; CPU iPhone OS 18_0 like Mac OS X) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/18.0 Mobile/15E148 Safari/604.1" forHTTPHeaderField:@"User-Agent"];
    __block NSData *out = nil;
    dispatch_semaphore_t sem = dispatch_semaphore_create(0);
    [[NSURLSession.sharedSession dataTaskWithRequest:r completionHandler:^(NSData *d, NSURLResponse *resp, NSError *e) {
        NSInteger code = [resp isKindOfClass:[NSHTTPURLResponse class]] ? ((NSHTTPURLResponse *)resp).statusCode : 0;
        if (code == 200) out = d;
        dispatch_semaphore_signal(sem);
    }] resume];
    dispatch_semaphore_wait(sem, dispatch_time(DISPATCH_TIME_NOW, (int64_t)(40 * NSEC_PER_SEC)));
    return out;
}

// A picture as RGBA (rows top to bottom, not premultiplied), no side over max.
static std::vector<uint8_t> BallRGBA(UIImage *im, size_t max, int &ow, int &oh) {
    std::vector<uint8_t> px;
    CGImageRef cg = im.CGImage;
    if (!cg) return px;
    size_t w = CGImageGetWidth(cg), h = CGImageGetHeight(cg);
    if (MAX(w, h) > max) { double k = (double)max / MAX(w, h); w = MAX((size_t)1, (size_t)(w * k)); h = MAX((size_t)1, (size_t)(h * k)); }
    px.resize(w * h * 4);
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGContextRef ctx = CGBitmapContextCreate(px.data(), w, h, 8, w * 4, cs, kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
    CGColorSpaceRelease(cs);
    if (!ctx) { px.clear(); return px; }
    CGContextDrawImage(ctx, CGRectMake(0, 0, w, h), cg);
    CGContextRelease(ctx);
    for (size_t i = 0; i < w * h; i++) {   // un-premultiply (the cut-out's soft edge)
        uint8_t *q = &px[i * 4];
        if (q[3] && q[3] < 255) for (int k = 0; k < 3; k++) q[k] = (uint8_t)MIN(255, q[k] * 255 / q[3]);
    }
    ow = (int)w; oh = (int)h;
    return px;
}

// "Find a ball": the maker, then the ball (the built-in list, BFBallBrandsJson / BFBallFindJson), then the import.
static NSArray *BallJson(const Str &s) {
    id a = [NSJSONSerialization JSONObjectWithData:[NS(s) dataUsingEncoding:NSUTF8StringEncoding] options:0 error:nil];
    return [a isKindOfClass:[NSArray class]] ? a : @[];
}
- (void)findBallTapped {
    [self.ballField resignFirstResponder];
    NSArray *brands = BallJson(BFBallBrandsJson());
    NSMutableArray *titles = [NSMutableArray array];
    for (NSDictionary *b in brands) {
        int n = [b[@"count"] intValue], t = [b[@"turntables"] intValue];
        [titles addObject:t ? [NSString stringWithFormat:@"%@  (%d, %d with a 360\u00B0 view)", b[@"brand"], n, t] : [NSString stringWithFormat:@"%@  (%d)", b[@"brand"], n]];
    }
    __weak BFMenu *weak = self;
    BFShowChoices(@"Find a ball", @"Pick the maker, then the ball. Balls the game already has aren't listed. A 360\u00B0 view makes the whole ball; the others come from one photo.", titles, -1, ^(NSInteger i) {
        if (i >= 0 && i < (NSInteger)brands.count) [weak showBalls:BallJson(BFBallFindJson(StrOf(brands[i][@"brand"]), Str())) title:brands[i][@"brand"] withBrand:NO];
    });
}
- (void)showBalls:(NSArray *)balls title:(NSString *)title withBrand:(BOOL)withBrand {
    NSMutableArray *titles = [NSMutableArray array];
    for (NSDictionary *b in balls)
        [titles addObject:[NSString stringWithFormat:@"%@%@%@%@", withBrand ? [b[@"brand"] stringByAppendingString:@" "] : @"", b[@"name"],
                           [b[@"turntable"] boolValue] ? @"  \u00B7 360\u00B0" : @"", [b[@"checked"] boolValue] ? @"  \u2713" : @""]];
    __weak BFMenu *weak = self;
    BFShowFilterList(title, @"360\u00B0: the whole ball from its maker's 360\u00B0 view. \u2713: checked, comes out right.", titles, @"", ^(NSInteger i) {
        BFMenu *m = weak;
        if (!m || i < 0 || i >= (NSInteger)balls.count) return;
        m.ballField.text = balls[i][@"url"];
        [m importBallTapped];
    });
}

// The ready-made balls as a list to pick from (the same sheet as Find a ball; a UIMenu dropdown didn't open in the game).
- (void)readyMadeTapped {
    NSMutableArray<NSString *> *titles = [NSMutableArray array];
    for (NSDictionary *b in self.ballPresets) [titles addObject:b[@"name"] ?: @""];
    if (!titles.count) return;
    __weak BFMenu *weak = self;
    BFShowChoices(@"Ready-made balls", @"Checked: they come out right.", titles, -1, ^(NSInteger i) { [weak ballPresetPicked:i]; });
}
- (void)ballPresetPicked:(NSInteger)i {   // a ready-made ball from the dropdown: imported like its link
    if (i < 0 || (NSUInteger)i >= self.ballPresets.count) return;
    self.ballField.text = self.ballPresets[i][@"url"];
    [self importBallTapped];
}

// A custom ball: the page, Storm's 360-degree frames if it has them, its photo (NSURLSession, decoded to RGBA
// here); the rest in CustomBalls.inc.
- (void)importBallTapped {
    [self.ballField resignFirstResponder];
    NSString *link = [self.ballField.text stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
    if (!link.length) { self.ballStatus.text = @"Type a ball's name or paste its page first, or tap Find a ball."; return; }
    NSString *low = link.lowercaseString;
    BOOL isLink = [low hasPrefix:@"http"] || [low containsString:@"www."] || [low containsString:@".com"] || ([low containsString:@"."] && [low containsString:@"/"]);
    if (!isLink) {   // a name (even with a slash, Identity B/C/P): the built-in list
        NSArray *hits = BallJson(BFBallFindJson(Str(), StrOf(link)));
        BOOL one = hits.count == 1 || (hits.count > 1 && [hits[0][@"exact"] boolValue] && ![hits[1][@"exact"] boolValue]);
        if (!hits.count) { self.ballStatus.text = [NSString stringWithFormat:@"No ball called \u201C%@\u201D in the list. Tap Find a ball to browse by maker, or paste the link to its page.", link]; return; }
        if (!one) { [self showBalls:hits title:[NSString stringWithFormat:@"Balls matching \u201C%@\u201D", link] withBrand:YES]; return; }
        self.ballField.text = link = hits[0][@"url"];
    }
    self.ballStatus.text = @"Reading the page\u2026";
    __weak BFMenu *weak = self;
    void (^say)(NSString *, BOOL) = ^(NSString *msg, BOOL last) {
        dispatch_async(dispatch_get_main_queue(), ^{ BFMenu *m = weak; if (!m) return; m.ballStatus.text = msg; if (last) [m refreshBallList]; });
    };
    NSString *url = NS(BFBallFetchUrl(StrOf(link)));
    NSURL *u = [NSURL URLWithString:url];
    if (!u) { say(@"Couldn't import that ball: that isn't a web address.", YES); return; }
    Str readyMade = BFBallReadyMade(StrOf(link));   // a ready-made ball with its own numbers: no page to read
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
        Str parsed = readyMade;
        if (parsed.empty()) {
            NSInteger code = 0;
            NSData *d = [weak ballFetchSync:u code:&code];
            if (!d) { say([NSString stringWithFormat:@"Couldn't import that ball: the site answered %ld.", (long)code], YES); return; }
            parsed = BFBallParse(StrOf(url), Str((const char *)d.bytes, d.length));
        }
        NSDictionary *p = [NSJSONSerialization JSONObjectWithData:[NS(parsed) dataUsingEncoding:NSUTF8StringEncoding] options:0 error:nil];
        if (![p isKindOfClass:[NSDictionary class]] || ![p[@"ok"] boolValue]) {
            say([NSString stringWithFormat:@"Couldn't import that ball: %@", [p isKindOfClass:[NSDictionary class]] ? p[@"error"] : @"nothing found"], YES);
            return;
        }
        NSString *found = p[@"name"], *spin = p[@"spin"];
        NSString *wu = p[@"weightsUrl"], *wb = p[@"weightsBody"];
        if (wu.length && wb.length) {   // Storm-family: the page shows one weight's RG; the store has the 15 lb ball's
            say([NSString stringWithFormat:@"Found %@, getting its 15 lb specs\u2026", found], NO);
            NSURL *wurl = [NSURL URLWithString:wu];
            NSData *wd = wurl ? [weak ballPostSync:wurl json:wb] : nil;
            BFBallWeights(wd ? Str((const char *)wd.bytes, wd.length) : Str());   // nothing back: the page's numbers stay
        }
        int frames = [p[@"frames"] intValue], got = 0;
        NSArray *sides = [p[@"frameUrls"] isKindOfClass:[NSArray class]] && [p[@"frameUrls"] count] ? p[@"frameUrls"] : nil;   // a ready-made ball's photos
        say([NSString stringWithFormat:@"Found %@, getting its picture\u2026", found], NO);
        for (int k = 0; (spin.length || sides) && k < frames; k++) {   // Storm's 360-degree view, or photos of the ball's sides
            NSURL *fu = sides ? ([sides[k] isKindOfClass:[NSString class]] ? [NSURL URLWithString:sides[k]] : nil)
                              : [NSURL URLWithString:[spin stringByAppendingFormat:@"%05d.png", k]];
            NSData *fd = fu ? [weak ballFetchSync:fu code:nil] : nil;
            UIImage *fi = fd ? [UIImage imageWithData:fd] : nil;
            if (!fi) { if (k == 0 && !sides) break; continue; }      // no viewer after all: the photo alone
            int w = 0, h = 0;
            std::vector<uint8_t> px = BallRGBA(fi, sides ? 1000 : 480, w, h);
            if (!px.empty() && BFBallAddFrame(k, frames, px.data(), w, h)) got++;
            if (sides) say([NSString stringWithFormat:@"Found %@, getting its photos (%d/%d)\u2026", found, got, frames], NO);
            else if (got % 6 == 0 && got) say([NSString stringWithFormat:@"Found %@, getting its 360\u00B0 view (%d/%d)\u2026", found, got, frames], NO);
        }
        NSURL *iu = [NSURL URLWithString:p[@"image"]];
        NSData *img = iu ? [weak ballFetchSync:iu code:nil] : nil;
        UIImage *im = img ? [UIImage imageWithData:img] : nil;
        int w = 0, h = 0;
        std::vector<uint8_t> px = im ? BallRGBA(im, 1600, w, h) : std::vector<uint8_t>();   // plenty for a 512 sheet
        NSDictionary *b = [NSJSONSerialization JSONObjectWithData:[NS(BFBallBuild(px.empty() ? nullptr : px.data(), w, h)) dataUsingEncoding:NSUTF8StringEncoding] options:0 error:nil];
        if (![b isKindOfClass:[NSDictionary class]] || ![b[@"ok"] boolValue]) {
            say([NSString stringWithFormat:@"Couldn't import that ball: %@", [b isKindOfClass:[NSDictionary class]] ? b[@"error"] : @"it couldn't be made"], YES);
            return;
        }
        say([NSString stringWithFormat:@"Added %@%@: %@. It's the ball in use: it joins your arsenal in Practice.", b[@"name"],
             [b[@"turntable"] boolValue] ? @" (from its 360\u00B0 view)"
             : [b[@"frontBack"] boolValue] ? @" (from photos of its front and back)"
             : [b[@"views"] intValue] ? [NSString stringWithFormat:@" (from %d photos of its sides)", [b[@"views"] intValue]] : @"", b[@"line"]], YES);
        if ([b[@"rgAsk"] boolValue])   // no RG / differential on the page, or a light ball's: ask for the 15 lb ones
            dispatch_async(dispatch_get_main_queue(), ^{ [weak askRgFor:[b[@"id"] intValue] name:b[@"name"] rg:[b[@"rg"] floatValue] diff:[b[@"diff"] floatValue] why:b[@"rgWhy"]]; });
    });
}

static void ClearStack(UIStackView *s) { for (UIView *v in s.arrangedSubviews) { [s removeArrangedSubview:v]; [v removeFromSuperview]; } }

// The ball in your hand (2.0.1; else the one in use): its spinning preview, what was read from its page, its picture,
// drill and RG; the library under it: each ball with Use, Drill, RG and Remove.
- (void)refreshBallList {
    ClearStack(self.ballListStack);
    ClearStack(self.ballPicStack);
    NSArray *a = [NSJSONSerialization JSONObjectWithData:[NS(BFBallListJson()) dataUsingEncoding:NSUTF8StringEncoding] options:0 error:nil];
    if (![a isKindOfClass:[NSArray class]]) a = @[];
    NSDictionary *active = nil, *held = nil;
    self.ballList = a;
    NSDictionary *rs = [NSJSONSerialization JSONObjectWithData:[NS(BFRackStateJson()) dataUsingEncoding:NSUTF8StringEncoding] options:0 error:nil];
    NSInteger ra = [rs[@"active"] integerValue];
    NSArray *rn = rs[@"names"];
    NSString *rackOn = ra > 0 && [rn isKindOfClass:[NSArray class]] && ra < (NSInteger)rn.count ? rn[ra] : @"";
    // Your balls (2.0.1): folded at first (a long list was daunting); each ball: on the rack or not, and Ball mods
    for (NSDictionary *b in a) {
        if (![b isKindOfClass:[NSDictionary class]]) continue;
        if ([b[@"active"] boolValue]) active = b;
        if ([b[@"held"] boolValue]) held = b;
    }
    if (a.count) {
        UIButton *fold = [self button:[NSString stringWithFormat:@"%@  Your balls (%lu)", self.ballsOpen ? @"\u25BE" : @"\u25B8", (unsigned long)a.count]
                               filled:NO small:YES action:@selector(ballsFoldTapped)];
        fold.contentHorizontalAlignment = UIControlContentHorizontalAlignmentLeft;
        [self.ballListStack addArrangedSubview:fold];
    }
    for (NSDictionary *b in self.ballsOpen ? a : @[]) {
        if (![b isKindOfClass:[NSDictionary class]]) continue;
        BOOL on = [b[@"onRack"] boolValue], inHand = [b[@"held"] boolValue];
        NSString *tag = inHand ? @"  \u270B in your hand" : on ? @"  \u2022 on the rack" : @"";
        UILabel *name = [self label:[NSString stringWithFormat:@"%@ %@%@", b[@"brand"], b[@"name"], tag] size:14 weight:UIFontWeightBold color:on || inHand ? Accent() : UIColor.whiteColor];
        name.numberOfLines = 0;
        UILabel *line = [self label:b[@"line"] size:12 weight:UIFontWeightRegular color:Dim(0.6)];
        line.numberOfLines = 0;
        UIStackView *text = [[UIStackView alloc] initWithArrangedSubviews:@[name, line]];
        text.axis = UILayoutConstraintAxisVertical;
        text.spacing = 2;
        // one button for the rack (a rack preset on: in it or not; none on: the ball in use), one for its mods
        UIButton *rack = [self button:on ? @"Remove from rack" : @"Add to rack" filled:!on small:YES action:@selector(rackBallTapped:)];
        rack.tag = [b[@"id"] integerValue] * (on ? -1 : 1);
        UIButton *mods = [self button:@"Ball mods\u2026" filled:[b[@"rgAsk"] boolValue] small:YES action:@selector(drillBallTapped:)];
        mods.tag = [b[@"id"] integerValue];
        UIStackView *row = [self hstack:@[rack, mods] spacing:8];
        row.distribution = UIStackViewDistributionFillEqually;
        [self.ballListStack addArrangedSubview:text];
        [self.ballListStack addArrangedSubview:row];
    }
    NSDictionary *shown = held ?: active;              // the spinning ball (BFBallPreview picks the same one)
    BOOL has = shown != nil;
    self.ballSpin.hidden = self.ballDetails.hidden = self.ballPicStack.hidden = !has;
    [(BFBallSpin *)self.ballSpin reload];
    if (!has) return;
    // the shown ball: its name and one line; the page's long details only when asked (2.0.1)
    NSString *head = [NSString stringWithFormat:@"%@ %@ (%@)\n%@", shown[@"brand"], shown[@"name"], held ? @"in your hand" : @"in use", shown[@"line"] ?: @""];
    self.ballDetails.text = self.ballDetailsOpen ? [NSString stringWithFormat:@"%@ %@ (%@)\n%@", shown[@"brand"], shown[@"name"], held ? @"in your hand" : @"in use", shown[@"details"]] : head;
    active = shown;
    self.ballPicStack.tag = [active[@"id"] integerValue];
    self.ballRgFor = active;
    UIButton *mods = [self button:[NSString stringWithFormat:@"Ball mods (%@)\u2026", active[@"layout"] ?: @"pin down"] filled:YES small:YES action:@selector(drillTapped)];
    UIButton *pic = [self button:@"Picture\u2026" filled:NO small:YES action:@selector(pictureTapped)];
    UIStackView *row = [self hstack:@[ mods, pic ] spacing:8];
    row.distribution = UIStackViewDistributionFillProportionally;
    [self.ballPicStack addArrangedSubview:row];
    UIButton *det = [self button:self.ballDetailsOpen ? @"\u25BE Fewer details" : @"\u25B8 All its details" filled:NO small:YES action:@selector(ballDetailsTapped)];
    det.contentHorizontalAlignment = UIControlContentHorizontalAlignmentLeft;
    [self.ballPicStack addArrangedSubview:det];
}
- (void)ballsFoldTapped { self.ballsOpen = !self.ballsOpen; [self refreshBallList]; }
- (void)ballDetailsTapped { self.ballDetailsOpen = !self.ballDetailsOpen; [self refreshBallList]; }
// The shown ball's picture: your own (a ball photo, or any picture to wrap round it) or the website's.
- (void)pictureTapped {
    BOOL site = NO;
    for (NSDictionary *b in self.ballList) if ([b isKindOfClass:[NSDictionary class]] && [b[@"id"] integerValue] == self.ballPicStack.tag) site = [b[@"custom"] boolValue];
    NSArray *opts = site ? @[ @"Use my own picture", @"Back to the website's picture" ] : @[ @"Use my own picture" ];
    __weak BFMenu *weak = self;
    BFShowChoices(@"Its picture", @"Your own: a ball photo, or any picture to wrap round it.", opts, -1, ^(NSInteger i) {
        if (i == 0) [weak ownPictureTapped];
        else if (i == 1) [weak sitePictureTapped];
    });
}
// Add to rack / Remove from rack (tag: the ball, negative to take it off): the rack preset that's on, or with none on
// the ball in use.
- (void)rackBallTapped:(UIButton *)b {
    int ballId = (int)labs((long)b.tag);
    BOOL off = b.tag < 0;
    Str rack = off ? BFRackRemoveCustom(ballId) : BFRackAddCustom(ballId);
    if (!rack.empty()) self.ballStatus.text = [NSString stringWithFormat:off ? @"Taken off %@." : @"Added to %@.", NS(rack)];
    else BFBallSelect(off ? 0 : ballId);
    [self refreshRacks];
    [self refreshBallList];
}

// RG and differential for a ball (the page had none, or you have the box's numbers): BFBallSetRg.
- (void)rgTapped {
    NSDictionary *a = self.ballRgFor;
    if (a) [self askRgFor:[a[@"id"] intValue] name:a[@"name"] rg:[a[@"rg"] floatValue] diff:[a[@"diff"] floatValue] why:nil];
}
- (void)askRgFor:(int)ballId name:(NSString *)name rg:(float)rg diff:(float)diff why:(NSString *)why {
    __weak BFMenu *weak = self;
    NSString *sub = why.length ? why : @"The 15 lb numbers from its box or a review. Hook and Length follow them.";
    BFAskNumbers([NSString stringWithFormat:@"RG and differential: %@", name], sub, @[@"RG (2.300 to 2.900)", @"Differential (0.000 to 0.080)"],
                 @[[NSString stringWithFormat:@"%.3f", rg], [NSString stringWithFormat:@"%.3f", diff]], ^(NSArray<NSString *> *v) {
        NSDictionary *r = [NSJSONSerialization JSONObjectWithData:[NS(BFBallSetRg(ballId, v[0].floatValue, v[1].floatValue)) dataUsingEncoding:NSUTF8StringEncoding] options:0 error:nil];
        BFMenu *m = weak;
        if (!m) return;
        m.ballStatus.text = [r isKindOfClass:[NSDictionary class]] && [r[@"ok"] boolValue]
            ? [NSString stringWithFormat:@"%@: %@.", name, r[@"line"]]
            : [NSString stringWithFormat:@"Couldn't use those numbers: %@.", [r isKindOfClass:[NSDictionary class]] ? r[@"error"] : @"?"];
        [m refreshBallList];
    });
}

// The drill screen for the ball in use: where its design sits under the finger holes, pin down or pin up.
- (void)drillTapped {
    __weak BFMenu *weak = self;
    BFShowDrill((int)self.ballPicStack.tag, ^(NSString *m) {
        BFMenu *me = weak;
        if (!me) return;
        if (m.length) me.ballStatus.text = m;
        [me refreshBallList];
    });
}

// The release window's Drill / RG / diff copies ("drill <id>" / "rg <id>", BFReleaseTapAt): BowlingPlus's panel for that ball.
- (void)openReleaseTap:(NSString *)what {
    NSArray *w = [what componentsSeparatedByString:@" "];
    if (w.count < 2) return;
    int ballId = [w[1] intValue];
    if ([w[0] isEqual:@"drill"] || [w[0] isEqual:@"mods"]) {   // (the Ball mods screen: drilling, surface, RG)
        __weak BFMenu *weak = self;
        BFShowDrill(ballId, ^(NSString *m) { [weak refreshBallList]; });
        return;
    }
    NSArray *a = [NSJSONSerialization JSONObjectWithData:[NS(BFBallListJson()) dataUsingEncoding:NSUTF8StringEncoding] options:0 error:nil];
    if (![a isKindOfClass:[NSArray class]]) return;
    for (NSDictionary *b in a)
        if ([b isKindOfClass:[NSDictionary class]] && [b[@"id"] intValue] == ballId)
            [self askRgFor:ballId name:b[@"name"] rg:[b[@"rg"] floatValue] diff:[b[@"diff"] floatValue] why:nil];
}
// One ball's drill screen or RG / differential from its own row in Your balls (2.0.1: every ball, not only the one in use).
- (NSDictionary *)ballWithId:(NSInteger)ballId {
    for (NSDictionary *b in self.ballList) if ([b isKindOfClass:[NSDictionary class]] && [b[@"id"] integerValue] == ballId) return b;
    return nil;
}
- (void)drillBallTapped:(UIButton *)b {
    __weak BFMenu *weak = self;
    BFShowDrill((int)b.tag, ^(NSString *m) { BFMenu *me = weak; if (!me) return; if (m.length) me.ballStatus.text = m; [me refreshBallList]; });
}

// ---- Racks (2.0.1): the presets, put on, edited, renamed, deleted; a new one from the rack as it is or picked
- (void)refreshRacks {
    ClearStack(self.rackStack);
    NSDictionary *d = [NSJSONSerialization JSONObjectWithData:[NS(BFRackListJson()) dataUsingEncoding:NSUTF8StringEncoding] options:0 error:nil];
    if (![d isKindOfClass:[NSDictionary class]]) d = @{};
    NSArray *racks = [d[@"racks"] isKindOfClass:[NSArray class]] ? d[@"racks"] : @[];
    NSInteger active = [d[@"active"] integerValue];
    UILabel *help = [self label:@"Up to 10 sets of balls to swap onto your rack in Practice. At the rack, the Quick bar's RACKS button shows a dial at the right: tap it for the next rack, or turn it. Rack 1 is your own (the game's), and leaving Practice puts it back." size:12 weight:UIFontWeightRegular color:Dim(0.6)];
    help.numberOfLines = 0;
    [self.rackStack addArrangedSubview:help];
    UISwitch *dial = [self switchOn:gBF.rackDial action:@selector(rackDialChanged:)];   // the same as the Quick bar's RACKS
    [self.rackStack addArrangedSubview:[self row:@"Dial at the rack" help:@"Also the Quick bar's RACKS button." control:dial]];
    if (![d[@"ready"] boolValue]) {
        UILabel *n = [self label:@"Open Practice once so BowlingPlus can list your balls." size:12 weight:UIFontWeightRegular color:Accent()];
        n.numberOfLines = 0;
        [self.rackStack addArrangedSubview:n];
    }
    for (NSDictionary *r in racks) {
        if (![r isKindOfClass:[NSDictionary class]]) continue;
        NSInteger i = [r[@"index"] integerValue];
        BOOL on = active == i + 1;
        NSMutableArray *names = [NSMutableArray array];
        for (NSDictionary *b in r[@"balls"]) if ([b isKindOfClass:[NSDictionary class]]) [names addObject:b[@"name"] ?: @""];
        UILabel *name = [self label:[NSString stringWithFormat:@"%@%@", r[@"name"], on ? @"  (on the rack)" : @""] size:14 weight:UIFontWeightBold color:on ? Accent() : UIColor.whiteColor];
        UILabel *line = [self label:names.count ? [names componentsJoinedByString:@", "] : @"No balls yet" size:12 weight:UIFontWeightRegular color:Dim(0.6)];
        line.numberOfLines = 0;
        UIButton *put = [self button:on ? @"On" : @"Put on" filled:!on small:YES action:@selector(rackPutOnTapped:)];
        put.tag = i + 1;
        UIButton *edit = [self button:@"Edit\u2026" filled:NO small:YES action:@selector(rackMoreTapped:)];   // its balls, name, delete
        edit.tag = i;
        UIStackView *row = [self hstack:@[put, edit] spacing:8];
        row.distribution = UIStackViewDistributionFillEqually;
        [self.rackStack addArrangedSubview:name];
        [self.rackStack addArrangedSubview:line];
        [self.rackStack addArrangedSubview:row];
    }
    if (active > 0) {
        UIButton *mine = [self button:@"Back to your rack" filled:NO small:YES action:@selector(rackPutOnTapped:)];
        mine.tag = 0;
        [self.rackStack addArrangedSubview:mine];
    }
    if (racks.count < 10) {
        UIButton *save = [self button:@"Save this rack as\u2026" filled:YES small:YES action:@selector(rackSaveTapped)];
        UIButton *pick = [self button:@"New rack\u2026" filled:NO small:YES action:@selector(rackNewTapped)];
        [self.rackStack addArrangedSubview:[self hstack:@[save, pick] spacing:8]];
    }
    self.racks = racks;
}
- (void)rackDialChanged:(UISwitch *)s { if (s.on != gBF.rackDial) BFRackDialToggle(); }
- (void)rackPutOnTapped:(UIButton *)b { BFRackSelect((int)b.tag); [self refreshRacks]; [self refreshBallList]; }
- (void)rackSaveTapped {
    __weak BFMenu *weak = self;
    BFAskText(@"Save this rack", @"The balls on your rack now (Practice), as a rack to swap back to.", @"Name", [NSString stringWithFormat:@"Rack %lu", (unsigned long)self.racks.count + 2], @"Save", ^(NSString *t) {
        BFRackSaveCurrent(Str(t.UTF8String ?: ""));
        [weak refreshRacks];
    });
}
- (void)rackNewTapped {
    __weak BFMenu *weak = self;
    BFAskText(@"New rack", @"Name it, then pick its balls.", @"Name", [NSString stringWithFormat:@"Rack %lu", (unsigned long)self.racks.count + 2], @"Next", ^(NSString *t) {
        [weak pickRack:-1 name:t current:@[]];
    });
}
- (void)rackEditTapped:(UIButton *)b {
    for (NSDictionary *r in self.racks)
        if ([r isKindOfClass:[NSDictionary class]] && [r[@"index"] integerValue] == b.tag) [self pickRack:b.tag name:r[@"name"] current:r[@"balls"]];
}
// A rack's Edit: change its balls, rename it, or delete it (2.0.1: one button, not three).
- (void)rackMoreTapped:(UIButton *)b {
    NSString *nm = @"";
    for (NSDictionary *r in self.racks) if ([r isKindOfClass:[NSDictionary class]] && [r[@"index"] integerValue] == b.tag) nm = r[@"name"];
    __weak BFMenu *weak = self;
    __weak UIButton *wb = b;
    BFShowChoices(nm, nil, @[ @"Change its balls\u2026", @"Rename\u2026", @"Delete" ], -1, ^(NSInteger k) {
        UIButton *x = wb;
        if (!x) return;
        if (k == 0) [weak rackEditTapped:x];
        else if (k == 1) [weak rackRenameTapped:x];
        else if (k == 2) [weak rackDeleteTapped:x];
    });
}
- (void)rackRenameTapped:(UIButton *)b {
    __weak BFMenu *weak = self;
    NSInteger i = b.tag;
    NSString *cur = @"";
    for (NSDictionary *r in self.racks) if ([r isKindOfClass:[NSDictionary class]] && [r[@"index"] integerValue] == i) cur = r[@"name"];
    BFAskText(@"Rename", nil, @"Name", cur, @"Save", ^(NSString *t) { BFRackRename((int)i, Str(t.UTF8String ?: "")); [weak refreshRacks]; });
}
- (void)rackDeleteTapped:(UIButton *)b {
    __weak BFMenu *weak = self;
    NSInteger i = b.tag;
    BFConfirm(@"Delete this rack?", @"Your balls stay; only this set goes.", @"Delete", ^{ BFRackDelete((int)i); [weak refreshRacks]; [weak refreshBallList]; });
}
// The picker for a preset's balls: your game balls, then your custom balls, up to your rack's slots.
- (void)pickRack:(NSInteger)index name:(NSString *)name current:(NSArray *)current {
    NSDictionary *c = [NSJSONSerialization JSONObjectWithData:[NS(BFRackChoicesJson()) dataUsingEncoding:NSUTF8StringEncoding] options:0 error:nil];
    if (![c isKindOfClass:[NSDictionary class]]) return;
    NSMutableArray *items = [NSMutableArray array], *keys = [NSMutableArray array];
    BOOL (^had)(NSString *, NSInteger) = ^BOOL(NSString *kind, NSInteger ballId) {
        for (NSDictionary *b in current) if ([b isKindOfClass:[NSDictionary class]] && [b[@"kind"] isEqual:kind] && [b[@"id"] integerValue] == ballId) return YES;
        return NO;
    };
    for (NSDictionary *g in c[@"game"]) {
        [items addObject:@{ @"title": g[@"name"] ?: @"", @"sub": @"A ball you own", @"on": @(had(@"game", [g[@"id"] integerValue])) }];
        [keys addObject:@{ @"kind": @"game", @"id": g[@"id"] ?: @0 }];
    }
    for (NSDictionary *g in c[@"custom"]) {
        [items addObject:@{ @"title": g[@"name"] ?: @"", @"sub": @"Your custom ball", @"on": @(had(@"custom", [g[@"id"] integerValue])) }];
        [keys addObject:@{ @"kind": @"custom", @"id": g[@"id"] ?: @0 }];
    }
    NSInteger slots = MAX(1, MIN(10, [c[@"slots"] integerValue] ?: 10));
    __weak BFMenu *weak = self;
    BFShowPick(name ?: @"Rack", [NSString stringWithFormat:@"Up to %ld balls (your rack's slots).%@", (long)slots, [c[@"ready"] boolValue] ? @"" : @" Open Practice once to list the balls you own."],
               items, slots, ^(NSArray<NSNumber *> *picked) {
        NSMutableArray *balls = [NSMutableArray array];
        for (NSNumber *n in picked) [balls addObject:keys[n.integerValue]];
        NSData *j = [NSJSONSerialization dataWithJSONObject:@{ @"name": name ?: @"Rack", @"balls": balls } options:0 error:nil];
        NSString *js = [[NSString alloc] initWithData:j encoding:NSUTF8StringEncoding] ?: @"{}";
        BFRackSet((int)index, Str(js.UTF8String));
        [weak refreshRacks];
        [weak refreshBallList];
    });
}
- (void)sitePictureTapped { BFBallUseSitePicture((int)self.ballPicStack.tag); self.ballStatus.text = @"Back to the website's picture."; [self refreshBallList]; }
- (void)ownPictureTapped {
    int ballId = (int)self.ballPicStack.tag;
    __weak BFMenu *weak = self;
    BFPictureImagePick(^(NSString *m) { if (m.length) weak.ballStatus.text = m; }, ^(UIImage *img) {
        if (!img) return;
        weak.ballStatus.text = @"Making its look from your picture\u2026";
        dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
            int w = 0, h = 0;
            std::vector<uint8_t> px = BallRGBA(img, 1600, w, h);
            NSDictionary *r = [NSJSONSerialization JSONObjectWithData:[NS(BFBallUsePicture(ballId, px.empty() ? nullptr : px.data(), w, h)) dataUsingEncoding:NSUTF8StringEncoding] options:0 error:nil];
            NSString *msg = [r isKindOfClass:[NSDictionary class]] && [r[@"ok"] boolValue] ? [NSString stringWithFormat:@"Your picture is on it (%@).", r[@"how"]]
                          : [NSString stringWithFormat:@"Couldn't use that picture: %@", [r isKindOfClass:[NSDictionary class]] ? r[@"error"] : @"it couldn't be read"];
            dispatch_async(dispatch_get_main_queue(), ^{ weak.ballStatus.text = msg; [weak refreshBallList]; });
        });
    });
}

- (void)resumeTapped {
    BFExitSafeMode();
    [self refresh];
}

- (void)refresh {
    self.statusLabel.text = NS(BFStatusLine());
    self.resumeButton.hidden = !gBFSafeMode;
    NSString *ball = NS(BFBallLine());
    self.ballLabel.text = ball;
    self.ballLabel.hidden = ball.length == 0;
    NSString *cb = NS(BFBallStatus());
    self.ballRackLabel.text = cb;
    self.ballRackLabel.hidden = cb.length == 0;
    self.arsenalLabel.text = NS(BFArsenalLine());
    self.fpsLabel.text = NS(BFFpsLine());
    char ob[240];
    BFOilBallText(ob, sizeof(ob));
    self.oilBallLabel.text = ob[0] ? [@"In your hand: " stringByAppendingString:@(ob)] : @"Pick up a ball in Practice to see its type.";
    NSString *oil = NS(BFOilStatusLine());
    self.oilLabel.text = oil;
    self.oilLabel.hidden = oil.length == 0;
    self.autoSwitch.on = gBF.spareAuto;
    self.autoLabel.text = !gBF.spareAuto ? @"" : gBF.spareMode
        ? [NSString stringWithFormat:@"Auto-racking %@ every frame", BFPinsText(gBF.lastPinMask)]
        : @"Turn on Spare shooting mode to use Auto-rack";
    self.autoLabel.hidden = !gBF.spareAuto;
    self.arsenalLabel.hidden = self.arsenalLabel.text.length == 0;
    self.fpsLabel.hidden = self.fpsLabel.text.length == 0;
    self.pinImageLabel.hidden = self.pinImageLabel.text.length == 0;
    self.bgLabel.hidden = self.bgLabel.text.length == 0;
}

- (void)syncControls {
    [self syncHelpButton];
    for (UILabel *h in self.helpLabels) h.hidden = !gBF.menuHelp;
    self.skinSwitch.on = gBF.textureFix;
    self.pinPhysSwitch.on = gBF.pinPhys;
    self.pinRateSwitch.on = gBF.pinRate2x;
    if (!self.pinFricSlider.isTracking) self.pinFricSlider.value = gBF.pinFric >= 0.05f ? gBF.pinFric : RecommendedPinFric();
    [self updatePinFricLabel];
    self.pinPhysStats.text = NS(BFPinPhysStatus());
    self.unstickSwitch.on = gBF.unstick;
    self.ipv4Switch.on = gBF.gameIPv4;
    self.menuButtonSwitch.on = gBF.menuButton;
    self.ringerSwitch.on = gBF.ringerOff;
    self.fpsSwitch.on = gBF.fps120;
    self.oilMirrorSwitch.on = gBF.oilMirrorFix;
    self.oilBreakSwitch.on = gBF.oilBreakdown;
    self.oilInvisSwitch.on = gBF.oilInvisible;
    for (UISwitch *q in self.quickSwitches) q.on = (gBF.quickItems & (int)q.tag) != 0;
    if (self.tabs && self.tabs.selectedSegmentIndex != gBF.menuTab) { self.tabs.selectedSegmentIndex = gBF.menuTab; [self placeTabLine:gBF.menuTab]; [self showTab:gBF.menuTab]; }
    [self syncTraj];
    self.oilRealSwitch.on = gBF.oilReal; self.keepOilSwitch.on = gBF.keepOil; self.oilRingsSwitch.on = gBF.oilRings; self.wipeAutoSwitch.on = gBF.wipeAuto;
    [self syncOilWearButton];
    self.noTapSwitch.on = gBF.noTap9;
    self.rampsSwitch.on = gBF.rampsMode;
    self.roRampsSwitch.on = gBF.roRamps; self.roStoolsSwitch.on = gBF.roStools; self.roGatesSwitch.on = gBF.roGates;
    int lastRamps = BFRampsLastScore();
    self.rampsLabel.text = gBF.rampsBest > 0 ? [NSString stringWithFormat:@"Best game: %d%@", gBF.rampsBest, lastRamps >= 0 ? [NSString stringWithFormat:@" \u00B7 last: %d", lastRamps] : @""] : @"";
    self.rampsLabel.hidden = self.rampsLabel.text.length == 0;
    self.hideStatsSwitch.on = gBF.hideBallStats;
    self.realCoreSwitch.on = gBF.realCore;
    self.loftHudSwitch.on = gBF.loftHud;
    self.loftSwipeSwitch.on = gBF.loftSwipe;
    self.backupSwitch.on = BFLeftHand() == 1;
    if (!self.loftSlider.isTracking) self.loftSlider.value = fminf(fmaxf(gBF.loftFt, 0), BF_MAX_LOFT);
    [self updateLoftLabel];
    [self syncArsSortButton];
    self.oilThickSwitch.on = gBF.oilThickness;
    self.pinImageSwitch.on = gBF.pinImage;
    self.bgSwitch.on = gBF.bgImage;
    self.bgLabel.text = BFBgStatus();
    NSString *pinName = BFPinActiveName();
    self.pinImageLabel.text = gBF.pinImage && pinName ? [NSString stringWithFormat:@"%@ \u00B7 %@", pinName, NS(BFPinImageStatus())] : NS(BFPinImageStatus());
    self.oilColorButton.backgroundColor = gBF.oilHue < 0 ? [UIColor colorWithRed:0.86 green:0.70 blue:0.50 alpha:1]
                                                        : [UIColor colorWithHue:gBF.oilHue saturation:0.85 brightness:0.95 alpha:1];
    [self.oilColorButton setTitle:gBF.oilHue < 0 ? @"game" : @"" forState:UIControlStateNormal];
    self.oilColorButton.titleLabel.font = BPFont(10, UIFontWeightBold);
    [self.oilColorButton setTitleColor:[UIColor colorWithWhite:0.2 alpha:1] forState:UIControlStateNormal];
    self.spareSwitch.on = gBF.spareMode;
    self.autoSwitch.on = gBF.spareAuto;
    self.speedSlider.value = fminf(fmaxf(gBF.speedMult, 1.0f), BF_MAX_SPEED);
    self.spinSlider.value = fminf(fmaxf(gBF.spinMult, 0.5f), BF_MAX_SPIN);
    [self updateSpeedLabel];
}

#pragma mark - spare mode pin picker

- (UIButton *)pinButton:(int)pin {
    UIButton *b = [UIButton buttonWithType:UIButtonTypeCustom];
    b.tag = pin;
    [b setTitle:[NSString stringWithFormat:@"%d", pin] forState:UIControlStateNormal];
    b.titleLabel.font = BPFont(17, UIFontWeightBold);
    b.layer.cornerRadius = 23;
    b.layer.borderWidth = 2;
    b.translatesAutoresizingMaskIntoConstraints = NO;
    [b.widthAnchor constraintEqualToConstant:46].active = YES;
    [b.heightAnchor constraintEqualToConstant:46].active = YES;
    [b addTarget:self action:@selector(pinTapped:) forControlEvents:UIControlEventTouchUpInside];
    return b;
}

- (void)buildPickerIn:(UIView *)host {
    UIView *overlay = [[UIView alloc] initWithFrame:host.bounds];
    overlay.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    overlay.backgroundColor = [UIColor colorWithWhite:0 alpha:0.35];
    UIView *card = [self cardView];
    [overlay addSubview:card];
    UIStackView *stack = [self vstack];
    stack.spacing = 12;
    [card addSubview:stack];

    UIButton *x = [UIButton buttonWithType:UIButtonTypeSystem];            // leaves without changing anything
    [x setTitle:@"\u2715" forState:UIControlStateNormal];
    x.titleLabel.font = BPFont(20, UIFontWeightBold);
    [x setTitleColor:Dim(0.7) forState:UIControlStateNormal];
    x.contentHorizontalAlignment = UIControlContentHorizontalAlignmentRight;
    [x.widthAnchor constraintEqualToConstant:44].active = YES;
    [x.heightAnchor constraintEqualToConstant:36].active = YES;
    [x addTarget:self action:@selector(pickerClosed) forControlEvents:UIControlEventTouchUpInside];
    x.accessibilityLabel = @"Close without changes";
    [x setContentHuggingPriority:UILayoutPriorityRequired forAxis:UILayoutConstraintAxisHorizontal];
    self.pickerTitle = [self label:@"Spare mode: pick your pins" size:18 weight:UIFontWeightHeavy color:UIColor.whiteColor];
    self.pickerTitle.numberOfLines = 1;
    self.pickerTitle.adjustsFontSizeToFitWidth = YES;
    [stack addArrangedSubview:[self hstack:@[self.pickerTitle, x] spacing:8]];
    self.pickerHint = [self label:@"" size:12 weight:UIFontWeightRegular color:Dim(0.55)];
    [stack addArrangedSubview:self.pickerHint];

    // the rack as you see it from the foul line: back row on top, head pin at the bottom
    self.pinButtons = [NSMutableArray array];
    for (int i = 0; i < 10; i++) [self.pinButtons addObject:[self pinButton:i + 1]];
    UIStackView *tri = [UIStackView new];
    tri.axis = UILayoutConstraintAxisVertical;
    tri.spacing = 10;
    tri.alignment = UIStackViewAlignmentCenter;
    NSArray<NSArray<NSNumber *> *> *rows = @[ @[@7, @8, @9, @10], @[@4, @5, @6], @[@2, @3], @[@1] ];
    for (NSArray<NSNumber *> *r in rows) {
        NSMutableArray<UIView *> *views = [NSMutableArray array];
        for (NSNumber *pin in r) [views addObject:self.pinButtons[pin.intValue - 1]];
        [tri addArrangedSubview:[self hstack:views spacing:14]];
    }
    [stack addArrangedSubview:tri];

    NSArray<NSString *> *presetTitles = @[ @"10 pin", @"7 pin", @"7-10", @"Bucket" ];
    NSMutableArray<UIView *> *presets = [NSMutableArray array];
    for (NSUInteger i = 0; i < presetTitles.count; i++) {
        UIButton *b = [self button:presetTitles[i] filled:NO small:YES action:@selector(presetTapped:)];
        b.tag = (NSInteger)i;
        [presets addObject:b];
    }
    UIStackView *presetRow = [self hstack:presets spacing:8];
    presetRow.distribution = UIStackViewDistributionFillEqually;
    [stack addArrangedSubview:presetRow];

    UIStackView *quick = [self hstack:@[[self button:@"All" filled:NO small:YES action:@selector(allTapped)],
                                        [self button:@"None" filled:NO small:YES action:@selector(noneTapped)],
                                        [self button:@"Full rack" filled:NO small:YES action:@selector(skipTapped)]] spacing:8];
    quick.distribution = UIStackViewDistributionFillEqually;
    [stack addArrangedSubview:quick];
    self.rackButton = [self button:@"Rack 'em" filled:YES small:NO action:@selector(rackTapped)];
    self.autoButton = [self button:@"Auto (every frame)" filled:NO small:NO action:@selector(autoTapped)];
    UIStackView *go = [self hstack:@[self.rackButton, self.autoButton] spacing:8];
    go.distribution = UIStackViewDistributionFillEqually;
    [stack addArrangedSubview:go];

    CGFloat width = MIN(360, host.bounds.size.width - 24);
    [NSLayoutConstraint activateConstraints:@[
        [card.centerXAnchor constraintEqualToAnchor:overlay.centerXAnchor],
        [card.bottomAnchor constraintEqualToAnchor:overlay.safeAreaLayoutGuide.bottomAnchor constant:-12],
        [card.widthAnchor constraintEqualToConstant:width],
        [stack.topAnchor constraintEqualToAnchor:card.topAnchor],
        [stack.bottomAnchor constraintEqualToAnchor:card.bottomAnchor],
        [stack.leadingAnchor constraintEqualToAnchor:card.leadingAnchor],
        [stack.trailingAnchor constraintEqualToAnchor:card.trailingAnchor],
    ]];
    self.pickerOverlay = overlay;
}

- (void)updatePins {
    for (int i = 0; i < 10; i++) {
        UIButton *b = self.pinButtons[i];
        BOOL up = (self.pickerMask >> i) & 1;
        b.backgroundColor = up ? UIColor.whiteColor : UIColor.clearColor;
        b.layer.borderColor = (up ? UIColor.whiteColor : Dim(0.3)).CGColor;
        [b setTitleColor:(up ? [UIColor colorWithRed:0.78 green:0.12 blue:0.12 alpha:1] : Dim(0.4)) forState:UIControlStateNormal];
    }
    self.rackButton.enabled = self.autoButton.enabled = self.pickerMask != 0;
    self.rackButton.alpha = self.autoButton.alpha = self.pickerMask ? 1.0 : 0.4;
}

- (void)pinTapped:(UIButton *)b {
    self.pickerMask ^= (uint16_t)(1u << (b.tag - 1));
    [self updatePins];
}

- (void)presetTapped:(UIButton *)b {
    static const uint16_t masks[] = {
        1u << 9,                                       // 10 pin
        1u << 6,                                       // 7 pin
        (1u << 6) | (1u << 9),                         // 7-10 split
        (1u << 1) | (1u << 3) | (1u << 4) | (1u << 7)  // bucket 2-4-5-8
    };
    if (b.tag >= 0 && b.tag < 4) self.pickerMask = masks[b.tag];
    [self updatePins];
}

- (void)allTapped  { self.pickerMask = BF_ALL_PINS; [self updatePins]; }
- (void)noneTapped { self.pickerMask = 0; [self updatePins]; }

- (void)skipTapped {                                   // a full rack
    BOOL oneShot = self.pickerOneShot;
    [self hidePicker];
    if (oneShot) BFApplySpareSelectionNow(BF_ALL_PINS); else BFApplySpareSelection(BF_ALL_PINS);
}

- (void)rackTapped {
    if (!self.pickerMask) return;
    uint16_t m = self.pickerMask;
    BOOL oneShot = self.pickerOneShot;
    [self hidePicker];
    if (oneShot) BFApplySpareSelectionNow(m); else BFApplySpareSelection(m);
}

- (void)autoTapped {
    if (!self.pickerMask || self.pickerOneShot) return;
    uint16_t m = self.pickerMask;
    gBF.spareAuto = true;
    BFSaveConfig();
    [self hidePicker];
    BFApplySpareSelection(m);
}

- (void)pickerClosed {                                 // the X: nothing changes
    [self hidePicker];
    BFSpareDismissed();
}

#pragma mark - skip tutorial button

static UIViewController *TopController(void) {
    UIViewController *vc = HostWindow().rootViewController;
    while (vc.presentedViewController) vc = vc.presentedViewController;
    return vc;
}

- (void)setSkipVisible:(BOOL)visible {
    UIWindow *w = HostWindow();
    if (!visible || !w) { [self.skipButton removeFromSuperview]; return; }
    if (!self.skipButton) {
        UIButton *b = [self button:@"\u23ED Skip tutorial" filled:YES small:NO action:@selector(skipTutorialTapped)];
        b.translatesAutoresizingMaskIntoConstraints = NO;
        b.contentEdgeInsets = UIEdgeInsetsMake(8, 14, 8, 14);
        b.layer.shadowColor = UIColor.blackColor.CGColor;
        b.layer.shadowOpacity = 0.45;
        b.layer.shadowRadius = 6;
        b.layer.shadowOffset = CGSizeMake(0, 2);
        self.skipButton = b;
    }
    if (self.skipButton.superview != w) {
        [self.skipButton removeFromSuperview];
        [w addSubview:self.skipButton];
        [NSLayoutConstraint activateConstraints:@[
            [self.skipButton.trailingAnchor constraintEqualToAnchor:w.safeAreaLayoutGuide.trailingAnchor constant:-12],
            [self.skipButton.topAnchor constraintEqualToAnchor:w.safeAreaLayoutGuide.topAnchor constant:8],
        ]];
    }
    [w bringSubviewToFront:self.skipButton];
}

- (void)skipTutorialTapped {
    BFConfirm(@"Skip the tutorial?",
              @"This uses the game's own skip function: the tutorial gets marked as done and you go to the main screen, where you can log in to your account.",
              @"Skip", ^{
        [self setSkipVisible:NO];      // gone right away; the game won't show it again this session
        BFRequestSkipTutorial();
    });
}

- (void)showPickerWithMask:(uint16_t)mask oneShot:(BOOL)oneShot {
    UIWindow *w = HostWindow();
    if (!w) return;
    if (self.menuShowing) [self hideMenu];
    if (!self.pickerOverlay) [self buildPickerIn:w];
    self.pickerOneShot = oneShot;
    self.pickerTitle.text = oneShot ? @"Pick your pins" : @"Spare mode: pick your pins";
    self.pickerHint.text = oneShot
        ? @"Tap pins to add or remove them, then hit Rack 'em. This is just for this shot: next frame is a full rack again. Turn on Spare shooting mode in the menu to be asked every frame. Scores are just for fun."
        : @"Tap pins to add or remove them, then hit Rack 'em. Auto racks the same pins every frame until you turn it off (shake for the menu). The X leaves everything as it is. Scores in this mode are just for fun.";
    self.autoButton.hidden = oneShot;
    self.pickerMask = (mask & BF_ALL_PINS) ? (mask & BF_ALL_PINS) : BF_ALL_PINS;
    [self updatePins];
    self.pickerOverlay.frame = w.bounds;
    [w addSubview:self.pickerOverlay];
    [w bringSubviewToFront:self.pickerOverlay];
    self.pickerOverlay.alpha = 0;
    [UIView animateWithDuration:0.18 animations:^{ self.pickerOverlay.alpha = 1; }];
}

- (void)hidePicker { [self.pickerOverlay removeFromSuperview]; }
- (BOOL)pickerVisible { return self.pickerOverlay.superview != nil; }

@end

// ---- tapping the game's pin layouts (see Game.mm, BFPinTapAt) ----
@interface BFTapListener : NSObject <UIGestureRecognizerDelegate>
@end
@implementation BFTapListener
- (void)tapped:(UITapGestureRecognizer *)g {
    if (g.state != UIGestureRecognizerStateEnded) return;
    UIView *w = g.view;
    CGPoint p = [g locationInView:w];
    if (w.bounds.size.width < 1 || w.bounds.size.height < 1) return;
    float u = (float)(p.x / w.bounds.size.width), v = (float)(1.0 - p.y / w.bounds.size.height);
    Str rel = BFReleaseTapAt(u, v);   // (2.0.1: the release window's Drill / RG / diff copies)
    if (!rel.empty()) { [[BFMenu shared] openReleaseTap:NS(rel)]; return; }
    BFPinTapAt(u, v);
}
- (BOOL)gestureRecognizer:(UIGestureRecognizer *)g shouldReceiveTouch:(UITouch *)t {
    return !([[BFMenu shared] menuVisible] || [[BFMenu shared] pickerVisible]);
}
- (BOOL)gestureRecognizer:(UIGestureRecognizer *)g shouldRecognizeSimultaneouslyWithGestureRecognizer:(UIGestureRecognizer *)o { return YES; }
@end

static BFTapListener *sTapListener;
static UITapGestureRecognizer *sTapRecognizer;
static __weak UIWindow *sTapWindow;

void BFPinTapInstall(void) {
    static NSTimer *timer;
    if (timer) return;
    sTapListener = [BFTapListener new];
    timer = [NSTimer scheduledTimerWithTimeInterval:1.0 repeats:YES block:^(NSTimer *t) {
        id d = [UIApplication sharedApplication].delegate;
        UIWindow *w = [d respondsToSelector:@selector(window)] ? [d window] : HostWindow();   // the game's own window
        if (!w || w == sTapWindow) return;
        [sTapRecognizer.view removeGestureRecognizer:sTapRecognizer];
        sTapRecognizer = [[UITapGestureRecognizer alloc] initWithTarget:sTapListener action:@selector(tapped:)];
        sTapRecognizer.cancelsTouchesInView = NO;      // the game still gets every touch
        sTapRecognizer.delaysTouchesBegan = NO;
        sTapRecognizer.delaysTouchesEnded = NO;
        sTapRecognizer.delegate = sTapListener;
        [w addGestureRecognizer:sTapRecognizer];
        sTapWindow = w;
    }];
    [[NSRunLoop mainRunLoop] addTimer:timer forMode:NSRunLoopCommonModes];
}

void BFMenuToggle(void) {
    BFMenu *m = [BFMenu shared];
    if ([m pickerVisible]) return;     // finish picking pins first
    if ([m menuVisible]) [m hideMenu];
    else [m showMenu];
}
void BFMenuShowPinPicker(uint16_t mask) { [[BFMenu shared] showPickerWithMask:mask oneShot:NO]; }
void BFMenuShowPinPickerOneShot(uint16_t mask) { [[BFMenu shared] showPickerWithMask:mask oneShot:YES]; }
void BFMenuHidePinPicker(void) { [[BFMenu shared] hidePicker]; }
bool BFMenuPickerVisible(void) { return [[BFMenu shared] pickerVisible]; }
bool BFMenuPickerOneShot(void) { return [[BFMenu shared] pickerVisible] && [BFMenu shared].pickerOneShot; }
bool BFMenuVisible(void) { return [[BFMenu shared] menuVisible]; }
void BFMenuOpenRelease(const char *what) { [[BFMenu shared] openReleaseTap:@(what ?: "")]; }
void BFMenuSetSkipTutorialVisible(bool visible) { [[BFMenu shared] setSkipVisible:visible]; }
