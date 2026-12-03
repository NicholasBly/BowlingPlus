// Watches the game's own saved data on iOS (NSUserDefaults: Unity's PlayerPrefs, the game's saved login, the Facebook
// SDK's keys). Being signed out of Facebook after a few sessions, together with the on-screen button jumping back to
// the top (its spot was kept there too), points at that store being emptied between sessions. This counts its keys
// when you leave the game and again the moment the app's process starts (before the game can write anything), and
// says in the log and Copy debug info when they went missing, and whether that launch was an iOS prewarm or happened
// before the phone's first unlock (when the store can't be read). It only reads the store, never changes it.
#import <UIKit/UIKit.h>
#import "BFShared.h"

static NSString *const kWatchFile = @"saved_data_watch.json";

struct Counts { long keys, facebook, login; };
static Counts sEarly = { -1, -1, -1 };     // when the process started
static bool sPrewarm = false, sEarlyLocked = false;
static int sCleared = 0;                   // launches that found the store emptied (since this file began)
static NSString *sLast = @"not checked yet";

static Counts Count(void) {
    NSString *bid = [NSBundle mainBundle].bundleIdentifier;
    NSDictionary *d = bid ? [[NSUserDefaults standardUserDefaults] persistentDomainForName:bid] : nil;
    Counts c = { (long)d.count, 0, 0 };
    for (NSString *k in d) {
        if (![k isKindOfClass:[NSString class]]) continue;
        NSString *l = k.lowercaseString;
        if ([l containsString:@"facebook"] || [l hasPrefix:@"fbsdk"] || [l hasPrefix:@"com.facebook"]) c.facebook++;
        if ([l containsString:@"psw"] || [l containsString:@"password"] || [l containsString:@"userid"] || [l containsString:@"user_id"] ||
            [l containsString:@"login"]) c.login++;
    }
    return c;
}

// At process start (from BFStart, before the game runs): read only.
void BFSavedDataEarly(void) {
    sPrewarm = [[NSProcessInfo processInfo].environment[@"ActivePrewarm"] isEqualToString:@"1"];
    sEarly = Count();
    sEarlyLocked = sEarly.keys == 0;   // (an unreadable store reads as empty; UIApplication isn't up yet to ask)
}

static void Save(Counts c) {
    BFWriteJsonFile(kWatchFile, @{ @"keys": @(c.keys), @"facebook": @(c.facebook), @"login": @(c.login), @"cleared": @(sCleared),
                                   @"at": @([[NSDate date] timeIntervalSince1970]) });
}

// Once BowlingPlus starts (the app in front, its data readable): compare with when you last left the game.
void BFSavedDataCheck(void) {
    NSDictionary *last = BFReadJsonFile(kWatchFile);
    Counts now = Count();
    if ([last isKindOfClass:[NSDictionary class]]) {
        sCleared = [last[@"cleared"] intValue];
        long lk = [last[@"keys"] longValue], lf = [last[@"facebook"] longValue], ll = [last[@"login"] longValue];
        bool emptied = lk >= 10 && sEarly.keys >= 0 && sEarly.keys * 3 < lk;
        bool fbGone = lf > 0 && sEarly.facebook == 0;
        if (emptied || fbGone) sCleared++;
        sLast = [NSString stringWithFormat:@"when you left: %ld keys (Facebook %ld, login %ld) | at this launch's start: %ld (Facebook %ld, login %ld) | now: %ld (Facebook %ld) | prewarmed %d | %@",
                 lk, lf, ll, sEarly.keys, sEarly.facebook, sEarly.login, now.keys, now.facebook, sPrewarm,
                 emptied ? @"EMPTIED since last time" : fbGone ? @"Facebook keys GONE since last time" : @"all there"];
        if (emptied || fbGone)
            BFLog(@"saved data: the game's own saved data %@ since you last left (%ld keys -> %ld at start, Facebook %ld -> %ld); this launch was %@%@",
                  emptied ? @"was emptied" : @"lost its Facebook keys", lk, sEarly.keys, lf, sEarly.facebook,
                  sPrewarm ? @"an iOS prewarm" : @"a normal start", sEarlyLocked ? @", and the store read empty at first (before the first unlock?)" : @"");
    } else {
        sLast = [NSString stringWithFormat:@"first check: %ld keys (Facebook %ld, login %ld), prewarmed %d", now.keys, now.facebook, now.login, sPrewarm];
    }
    Save(now);
    // Each time you leave the game: what the store holds then (compared at the next launch)
    static id obs;
    if (!obs)
        obs = [[NSNotificationCenter defaultCenter] addObserverForName:UIApplicationDidEnterBackgroundNotification object:nil
                                                                 queue:[NSOperationQueue mainQueue]
                                                            usingBlock:^(NSNotification *n) {
            if ([UIApplication sharedApplication].protectedDataAvailable) Save(Count());
        }];
}

Str BFSavedDataLine(void) {
    return Fmt("saved data: emptied %d time(s) | %s", sCleared, StrOf(sLast));
}
