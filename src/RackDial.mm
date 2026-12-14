// 2.0.1: the rack presets' overlay at the rack (Practice): a name bar to swipe and a dial at the bottom right
// (src/shared/RackPresets.inc does the swapping; Android: RackDial.java). Shown when BFRackStateJson says so and the
// menu and its pop-ups are closed (the oil tab's lesson: never over the menu).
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
    CGContextSetFillColorWithColor(g, [UIColor colorWithRed:0.89 green:0.29 blue:0.29 alpha:1].CGColor);
    CGContextFillEllipseInRect(g, CGRectMake(-1.8, -9.8, 3.6, 3.6));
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

// The overlay: the bar (the rack's name, "n of N", a note; arrows; swipe it) and the dial, kept up to date.
@interface BFRackOverlay : NSObject
@property (nonatomic, strong) UIView *bar;
@property (nonatomic, strong) UILabel *name, *sub;
@property (nonatomic, strong) BFRackDialView *dial;
@property (nonatomic, strong) NSTimer *timer;
@end
@implementation BFRackOverlay
- (void)build {
    self.bar = [UIView new];
    self.bar.translatesAutoresizingMaskIntoConstraints = NO;
    self.bar.backgroundColor = [UIColor colorWithRed:0.04 green:0.12 blue:0.16 alpha:0.82];
    self.bar.layer.cornerRadius = 22;
    self.bar.layer.borderWidth = 1.5;
    self.bar.layer.borderColor = RDCyan().CGColor;
    UIButton *l = [UIButton buttonWithType:UIButtonTypeSystem], *r = [UIButton buttonWithType:UIButtonTypeSystem];
    for (UIButton *b in @[ l, r ]) {
        b.translatesAutoresizingMaskIntoConstraints = NO;
        [b setTitleColor:[UIColor colorWithWhite:0.95 alpha:1] forState:UIControlStateNormal];
        b.titleLabel.font = [UIFont systemFontOfSize:24 weight:UIFontWeightSemibold];
        [self.bar addSubview:b];
    }
    [l setTitle:@"‹" forState:UIControlStateNormal];
    [r setTitle:@"›" forState:UIControlStateNormal];
    [l addTarget:self action:@selector(prev) forControlEvents:UIControlEventTouchUpInside];
    [r addTarget:self action:@selector(next) forControlEvents:UIControlEventTouchUpInside];
    self.name = [UILabel new];
    self.sub = [UILabel new];
    for (UILabel *x in @[ self.name, self.sub ]) {
        x.translatesAutoresizingMaskIntoConstraints = NO;
        x.textAlignment = NSTextAlignmentCenter;
        x.adjustsFontSizeToFitWidth = YES;
        x.minimumScaleFactor = 0.7;
        [self.bar addSubview:x];
    }
    self.name.font = [UIFont systemFontOfSize:14 weight:UIFontWeightSemibold];
    self.name.textColor = [UIColor colorWithRed:0.88 green:0.96 blue:0.93 alpha:1];
    self.sub.font = [UIFont systemFontOfSize:10 weight:UIFontWeightRegular];
    self.sub.textColor = [UIColor colorWithWhite:1 alpha:0.6];
    [NSLayoutConstraint activateConstraints:@[
        [l.leadingAnchor constraintEqualToAnchor:self.bar.leadingAnchor constant:4], [l.centerYAnchor constraintEqualToAnchor:self.bar.centerYAnchor],
        [l.widthAnchor constraintEqualToConstant:32],
        [r.trailingAnchor constraintEqualToAnchor:self.bar.trailingAnchor constant:-4], [r.centerYAnchor constraintEqualToAnchor:self.bar.centerYAnchor],
        [r.widthAnchor constraintEqualToConstant:32],
        [self.name.leadingAnchor constraintEqualToAnchor:l.trailingAnchor], [self.name.trailingAnchor constraintEqualToAnchor:r.leadingAnchor],
        [self.name.topAnchor constraintEqualToAnchor:self.bar.topAnchor constant:5],
        [self.sub.leadingAnchor constraintEqualToAnchor:l.trailingAnchor], [self.sub.trailingAnchor constraintEqualToAnchor:r.leadingAnchor],
        [self.sub.topAnchor constraintEqualToAnchor:self.name.bottomAnchor constant:1],
    ]];
    UISwipeGestureRecognizer *sl = [[UISwipeGestureRecognizer alloc] initWithTarget:self action:@selector(next)];
    sl.direction = UISwipeGestureRecognizerDirectionLeft;
    UISwipeGestureRecognizer *sr = [[UISwipeGestureRecognizer alloc] initWithTarget:self action:@selector(prev)];
    sr.direction = UISwipeGestureRecognizerDirectionRight;
    [self.bar addGestureRecognizer:sl];
    [self.bar addGestureRecognizer:sr];
    self.dial = [[BFRackDialView alloc] initWithFrame:CGRectMake(0, 0, 96, 96)];
    self.dial.translatesAutoresizingMaskIntoConstraints = NO;
    __weak BFRackOverlay *weak = self;
    self.dial.picked = ^(NSInteger pos) { [weak show:RDDict(BFRackSelect((int)pos))]; };
}
- (void)next { [self show:RDDict(BFRackStep(1))]; }
- (void)prev { [self show:RDDict(BFRackStep(-1))]; }
// The state on the bar and the dial.
- (void)show:(NSDictionary *)st {
    NSArray *names = [st[@"names"] isKindOfClass:[NSArray class]] ? st[@"names"] : @[ @"Your rack" ];
    NSInteger a = [st[@"active"] integerValue];
    if (a < 0 || a >= (NSInteger)names.count) a = 0;
    self.name.text = names[a];
    NSString *note = st[@"note"];
    self.sub.text = [NSString stringWithFormat:@"%ld of %lu%@%@", (long)a + 1, (unsigned long)names.count, note.length ? @" · " : @"", note ?: @""];
    self.dial.count = MIN(10, (NSInteger)names.count);
    self.dial.active = a;
    [self.dial setNeedsDisplay];
}
- (void)tick {
    UIWindow *w = RDWindow();
    NSDictionary *st = RDDict(BFRackStateJson());
    BOOL show = w && [st[@"show"] boolValue] && !BFMenuVisible() && !BFMenuPickerVisible();
    if (!show) { [self.bar removeFromSuperview]; [self.dial removeFromSuperview]; return; }
    if (!self.bar) [self build];
    if (self.dial.superview != w) {
        [self.bar removeFromSuperview];
        [self.dial removeFromSuperview];
        [w addSubview:self.dial];
        [w addSubview:self.bar];
        UILayoutGuide *safe = w.safeAreaLayoutGuide;
        [NSLayoutConstraint activateConstraints:@[
            [self.dial.trailingAnchor constraintEqualToAnchor:safe.trailingAnchor constant:-16],
            [self.dial.bottomAnchor constraintEqualToAnchor:safe.bottomAnchor constant:-16],
            [self.dial.widthAnchor constraintEqualToConstant:96], [self.dial.heightAnchor constraintEqualToConstant:96],
            [self.bar.leadingAnchor constraintEqualToAnchor:safe.leadingAnchor constant:16],
            [self.bar.trailingAnchor constraintEqualToAnchor:self.dial.leadingAnchor constant:-8],
            [self.bar.centerYAnchor constraintEqualToAnchor:self.dial.centerYAnchor],
            [self.bar.heightAnchor constraintEqualToConstant:44],
        ]];
    }
    if (self.dial.preview < 0) [self show:st];
    [w bringSubviewToFront:self.dial];
    [w bringSubviewToFront:self.bar];
}
@end

static BFRackOverlay *sRackOverlay;

// Starts the overlay's half-second look (from BFOilUIStart).
void BFRackDialStart(void) {
    if (sRackOverlay) return;
    sRackOverlay = [BFRackOverlay new];
    sRackOverlay.timer = [NSTimer scheduledTimerWithTimeInterval:0.5 target:sRackOverlay selector:@selector(tick) userInfo:nil repeats:YES];
}
