// 2.0.1: the rack presets' overlay at the rack (Practice): a dial at the right with "Rack 2/3" above it; and the
// release window's Drill / RG buttons when the game-side copies aren't there (BFReleaseOverlay)
// (src/shared/RackPresets.inc does the swapping; Android: RackDial.java). Shown when BFRackStateJson says so (at the rack,
// the Quick bar's RACKS on) and the menu and its pop-ups are closed (the oil tab's lesson: never over the menu).
#import <UIKit/UIKit.h>
#include "BFShared.h"
#include <math.h>

// The game's window (not our presenter window above it).
static UIWindow *RDWindow(void) {
    UIWindow *fallback = nil;
    for (UIScene *scene in [UIApplication sharedApplication].connectedScenes) {
        if (![scene isKindOfClass:[UIWindowScene class]]) continue;
        for (UIWindow *w in ((UIWindowScene *)scene).windows) {
            if (w.windowLevel > UIWindowLevelAlert) continue;
            if (w.isKeyWindow) return w;
            if (!fallback && !w.hidden) fallback = w;
        }
    }
    return fallback;
}

static UIColor *RDCyan(void) { return [UIColor colorWithRed:0.36 green:0.79 blue:0.65 alpha:1]; }

// A JSON object from the shared code (empty when broken).
static NSDictionary *RDDict(const Str &json) {
    NSData *d = [[NSString stringWithUTF8String:json.c_str()] dataUsingEncoding:NSUTF8StringEncoding];
    id o = d ? [NSJSONSerialization JSONObjectWithData:d options:0 error:nil] : nil;
    return [o isKindOfClass:[NSDictionary class]] ? o : @{};
}

// The dial: a ball seen from the grip side, its grip turned to the position, ten pin-shaped notches round it.
@interface BFRackDialView : UIView
@property (nonatomic) NSInteger active, count, preview;   // position, positions saved (Your rack + presets), dragged to (-1 none)
@property (nonatomic, copy) void (^picked)(NSInteger pos);
@end
@implementation BFRackDialView
- (instancetype)initWithFrame:(CGRect)f {
    if ((self = [super initWithFrame:f])) {
        self.backgroundColor = UIColor.clearColor;
        self.preview = -1;
        [self addGestureRecognizer:[[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(tap)]];
        [self addGestureRecognizer:[[UIPanGestureRecognizer alloc] initWithTarget:self action:@selector(pan:)]];
    }
    return self;
}
// Notch k's angle (degrees, 0 up, clockwise): -150 to +150.
static CGFloat RDNotch(NSInteger k) { return -150 + k * (300.0 / 9.0); }
- (void)drawRect:(CGRect)rect {
    CGContextRef g = UIGraphicsGetCurrentContext();
    CGFloat s = MIN(self.bounds.size.width, self.bounds.size.height) / 96.0;
    CGContextTranslateCTM(g, self.bounds.size.width / 2, self.bounds.size.height / 2);
    CGContextScaleCTM(g, s, s);
    NSInteger shown = self.preview >= 0 ? self.preview : self.active;
    for (NSInteger k = 0; k < 10; k++) {   // the notches: pins round the dial
        CGFloat a = RDNotch(k) * M_PI / 180;
        CGContextSaveGState(g);
        CGContextTranslateCTM(g, sin(a) * 41, -cos(a) * 41);
        CGContextRotateCTM(g, a);
        UIColor *c = k == shown ? RDCyan() : k < self.count ? [UIColor colorWithWhite:0.95 alpha:1] : [UIColor colorWithWhite:0.95 alpha:0.25];
        CGContextSetFillColorWithColor(g, c.CGColor);
        CGContextFillEllipseInRect(g, CGRectMake(-2.6, -4.2, 5.2, 8.4));
        CGContextFillEllipseInRect(g, CGRectMake(-1.6, -7.2, 3.2, 3.6));   // the pin's head
        CGContextRestoreGState(g);
    }
    CGContextSetFillColorWithColor(g, [UIColor colorWithRed:0.106 green:0.063 blue:0.2 alpha:0.95].CGColor);
    CGContextFillEllipseInRect(g, CGRectMake(-30, -30, 60, 60));
    CGContextSetStrokeColorWithColor(g, RDCyan().CGColor);
    CGContextSetLineWidth(g, 2);
    CGContextStrokeEllipseInRect(g, CGRectMake(-30, -30, 60, 60));
    CGContextRotateCTM(g, RDNotch(shown) * M_PI / 180);   // the grip points at the position
    CGContextSetFillColorWithColor(g, [UIColor colorWithRed:0.02 green:0.01 blue:0.05 alpha:1].CGColor);
    CGContextFillEllipseInRect(g, CGRectMake(-11, -20, 8, 8));
    CGContextFillEllipseInRect(g, CGRectMake(3, -20, 8, 8));
    CGContextFillEllipseInRect(g, CGRectMake(-5, 5, 10, 10));
}
- (void)tap { if (self.picked && self.count > 1) self.picked((self.active + 1) % self.count); }
// Dragging round the dial: the notch nearest the finger lights; let go there to put it on.
- (void)pan:(UIPanGestureRecognizer *)p {
    CGPoint c = [p locationInView:self];
    CGFloat x = c.x - self.bounds.size.width / 2, y = c.y - self.bounds.size.height / 2;
    CGFloat deg = atan2(x, -y) * 180 / M_PI;
    NSInteger k = (NSInteger)lround((deg + 150) / (300.0 / 9.0));
    k = MAX(0, MIN(MIN(9, self.count - 1), k));
    if (p.state == UIGestureRecognizerStateEnded) {
        self.preview = -1;
        if (self.picked && k != self.active) self.picked(k);
    } else if (p.state == UIGestureRecognizerStateCancelled || p.state == UIGestureRecognizerStateFailed) self.preview = -1;
    else self.preview = k;
    [self setNeedsDisplay];
}
@end

// The overlay: the dial with a plain label above it ("Rack 2/3"; under it, small, the rack's own name when it isn't
// just "Rack 2", and any note), kept up to date. Polled every quarter second; a touch anywhere else (a throw, a button
// of the game's) hides it at once until the next look says it belongs (BFRackDialTouch).
@interface BFRackOverlay : NSObject
@property (nonatomic, strong) UILabel *label;
@property (nonatomic, strong) BFRackDialView *dial;
@property (nonatomic, strong) NSTimer *timer;
@property (nonatomic) BOOL away;              // a finger is down off the dial (a throw, a tap on the game)
@property (nonatomic) CFTimeInterval awayUntil;   // ...and half a second after it lifts
@end
@implementation BFRackOverlay
- (void)build {
    self.label = [UILabel new];
    self.label.translatesAutoresizingMaskIntoConstraints = NO;
    self.label.numberOfLines = 2;
    self.label.textAlignment = NSTextAlignmentCenter;
    self.label.adjustsFontSizeToFitWidth = YES;
    self.label.minimumScaleFactor = 0.7;
    self.label.layer.shadowColor = UIColor.blackColor.CGColor;   // readable on the lane's wood without a bubble
    self.label.layer.shadowOpacity = 0.9;
    self.label.layer.shadowRadius = 2;
    self.label.layer.shadowOffset = CGSizeZero;
    self.dial = [[BFRackDialView alloc] initWithFrame:CGRectMake(0, 0, 96, 96)];
    self.dial.translatesAutoresizingMaskIntoConstraints = NO;
    __weak BFRackOverlay *weak = self;
    self.dial.picked = ^(NSInteger pos) { [weak show:RDDict(BFRackSelect((int)pos))]; };
}
// The state on the label and the dial.
- (void)show:(NSDictionary *)st {
    NSArray *names = [st[@"names"] isKindOfClass:[NSArray class]] ? st[@"names"] : @[ @"Your rack" ];
    NSInteger a = [st[@"active"] integerValue];
    if (a < 0 || a >= (NSInteger)names.count) a = 0;
    NSString *head = [NSString stringWithFormat:@"Rack %ld/%lu", (long)a + 1, (unsigned long)names.count];
    NSString *name = names[a], *note = [st[@"note"] isKindOfClass:[NSString class]] ? st[@"note"] : @"";
    NSMutableArray *small = [NSMutableArray array];
    if (![name isEqualToString:[NSString stringWithFormat:@"Rack %ld", (long)a + 1]]) [small addObject:name];
    if (note.length) [small addObject:note];
    NSMutableAttributedString *t = [[NSMutableAttributedString alloc] initWithString:head attributes:@{
        NSFontAttributeName: [UIFont systemFontOfSize:14 weight:UIFontWeightBold], NSForegroundColorAttributeName: UIColor.whiteColor }];
    if (small.count) [t appendAttributedString:[[NSAttributedString alloc] initWithString:[@"\n" stringByAppendingString:[small componentsJoinedByString:@" · "]] attributes:@{
        NSFontAttributeName: [UIFont systemFontOfSize:10 weight:UIFontWeightMedium], NSForegroundColorAttributeName: [UIColor colorWithWhite:1 alpha:0.8] }]];
    self.label.attributedText = t;
    self.dial.count = MIN(10, (NSInteger)names.count);
    self.dial.active = a;
    [self.dial setNeedsDisplay];
}
- (void)hide { [self.label removeFromSuperview]; [self.dial removeFromSuperview]; }
- (void)tick {
    UIWindow *w = RDWindow();
    NSDictionary *st = RDDict(BFRackStateJson());
    BOOL away = self.away || CACurrentMediaTime() < self.awayUntil;
    BOOL show = w && !away && [st[@"show"] boolValue] && !BFMenuVisible() && !BFMenuPickerVisible();
    if (!show) { [self hide]; return; }
    if (!self.dial) [self build];
    if (self.dial.superview != w) {
        [self hide];
        [w addSubview:self.dial];
        [w addSubview:self.label];
        UILayoutGuide *safe = w.safeAreaLayoutGuide;
        [NSLayoutConstraint activateConstraints:@[
            // well above the bottom right corner: the game's orange replay button lives there
            [self.dial.trailingAnchor constraintEqualToAnchor:safe.trailingAnchor constant:-14],
            [self.dial.bottomAnchor constraintEqualToAnchor:safe.bottomAnchor constant:-116],
            [self.dial.widthAnchor constraintEqualToConstant:96], [self.dial.heightAnchor constraintEqualToConstant:96],
            [self.label.centerXAnchor constraintEqualToAnchor:self.dial.centerXAnchor],
            [self.label.bottomAnchor constraintEqualToAnchor:self.dial.topAnchor constant:2],
            [self.label.widthAnchor constraintEqualToConstant:128],
        ]];
    }
    if (self.dial.preview < 0) [self show:st];
    [w bringSubviewToFront:self.dial];
    [w bringSubviewToFront:self.label];
}
@end

static BFRackOverlay *sRackOverlay;

// The game's "Set up release" window showing one of your custom balls, when the game-side Drill / RG copies aren't
// there (src/shared/ReleaseButtons.inc, BFReleaseStateJson): two buttons of ours just above its Apply button (or at
// the top when its place isn't known) that open the drill screen (with Surface) or RG / diff for that ball.
@interface BFReleaseOverlay : NSObject
@property (nonatomic, strong) UIView *pill;
@property (nonatomic, strong) UIButton *drill, *rg;
@property (nonatomic) int ballId;
@property (nonatomic, strong) NSTimer *timer;
@end
@implementation BFReleaseOverlay
- (UIButton *)button:(NSString *)t action:(SEL)a {
    UIButton *b = [UIButton buttonWithType:UIButtonTypeSystem];
    [b setTitle:t forState:UIControlStateNormal];
    [b setTitleColor:[UIColor colorWithRed:0.04 green:0.12 blue:0.16 alpha:1] forState:UIControlStateNormal];
    b.titleLabel.font = [UIFont systemFontOfSize:13 weight:UIFontWeightBold];
    b.backgroundColor = RDCyan();
    b.layer.cornerRadius = 15;
    [b addTarget:self action:a forControlEvents:UIControlEventTouchUpInside];
    return b;
}
- (void)build {
    self.pill = [UIView new];
    self.drill = [self button:@"Drill / grit\u2026" action:@selector(drillTapped)];
    self.rg = [self button:@"RG / diff\u2026" action:@selector(rgTapped)];
    [self.pill addSubview:self.drill];
    [self.pill addSubview:self.rg];
    self.drill.frame = CGRectMake(0, 0, 118, 30);
    self.rg.frame = CGRectMake(126, 0, 104, 30);
    self.pill.frame = CGRectMake(0, 0, 230, 30);
}
- (void)drillTapped { if (self.ballId) BFMenuOpenRelease([NSString stringWithFormat:@"drill %d", self.ballId].UTF8String); }
- (void)rgTapped { if (self.ballId) BFMenuOpenRelease([NSString stringWithFormat:@"rg %d", self.ballId].UTF8String); }
- (void)tick {
    UIWindow *w = RDWindow();
    NSDictionary *st = RDDict(BFReleaseStateJson());
    BOOL show = w && [st[@"show"] boolValue] && [st[@"id"] intValue] > 0 && !BFMenuVisible() && !BFMenuPickerVisible();
    if (!show) { [self.pill removeFromSuperview]; self.ballId = 0; return; }
    if (!self.pill) [self build];
    self.ballId = [st[@"id"] intValue];
    if (self.pill.superview != w) { [self.pill removeFromSuperview]; [w addSubview:self.pill]; }
    CGSize W = w.bounds.size, P = self.pill.bounds.size;
    CGFloat x = (W.width - P.width) / 2, y = w.safeAreaInsets.top + 56;   // (no Apply button found: the top)
    NSArray *ap = [st[@"apply"] isKindOfClass:[NSArray class]] ? st[@"apply"] : nil;
    if (ap.count == 4) {                               // just above the Apply button (0..1, v up)
        CGFloat cx = ([ap[0] floatValue] + [ap[2] floatValue]) / 2 * W.width, top = (1 - [ap[3] floatValue]) * W.height;
        x = MAX(8, MIN(W.width - P.width - 8, cx - P.width / 2));
        y = MAX(w.safeAreaInsets.top + 4, top - P.height - 10);
    }
    self.pill.frame = CGRectMake(x, y, P.width, P.height);
    [w bringSubviewToFront:self.pill];
}
@end

static BFReleaseOverlay *sReleaseOverlay;

// Starts the overlay's quarter-second look (from BFOilUIStart).
void BFRackDialStart(void) {
    if (sRackOverlay) return;
    sRackOverlay = [BFRackOverlay new];
    sRackOverlay.timer = [NSTimer scheduledTimerWithTimeInterval:0.25 target:sRackOverlay selector:@selector(tick) userInfo:nil repeats:YES];
    sReleaseOverlay = [BFReleaseOverlay new];
    sReleaseOverlay.timer = [NSTimer scheduledTimerWithTimeInterval:0.25 target:sReleaseOverlay selector:@selector(tick) userInfo:nil repeats:YES];
}

// A finger came down at p (window points; the oil tab's touch watcher): anywhere but the dial, the overlay goes at once
// (the game is about to leave the rack, or a screen of its own is opening).
void BFRackDialTouch(float x, float y) {
    BFRackOverlay *o = sRackOverlay;
    if (!o || !o.dial.superview) return;
    if (CGRectContainsPoint(CGRectInset(o.dial.frame, -8, -8), CGPointMake(x, y))) return;
    o.away = YES;
    [o hide];
}

// All fingers up: the overlay may come back after half a second (if the game is still at the rack).
void BFRackDialTouchUp(void) {
    BFRackOverlay *o = sRackOverlay;
    if (!o || !o.away) return;
    o.away = NO;
    o.awayUntil = CACurrentMediaTime() + 0.5;
}
