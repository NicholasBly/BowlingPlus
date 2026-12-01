// Objective-C <-> the plain C++ values the shared game code (src/shared) uses: JSON values (src/Platform.h) to
// Foundation objects and back, for the oil library and editor (OilUI.mm). Strings: NS() and StrOf() in BFShared.h.
#import "BFShared.h"
#include <math.h>

// Json -> Foundation: objects -> NSDictionary, arrays -> NSArray, float grids -> NSData of floats, null -> nil.
// Whole numbers come back as integers and float-sized ones as floats, so a pattern saved from them reads as before.
id NSOfJson(const Json &j) {
    switch (j.t) {
    case Json::Null: return nil;
    case Json::Bool: return @(j.b);
    case Json::Num: {
        double v = j.n;
        if (v == floor(v) && fabs(v) < 9e15) return @((long long)v);
        if ((double)(float)v == v) return @((float)v);
        return @(v);
    }
    case Json::String: return NS(j.s);
    case Json::Floats: return j.fl ? [NSData dataWithBytes:j.fl->data() length:j.fl->size() * sizeof(float)] : [NSData data];
    case Json::Array: {
        NSMutableArray *a = [NSMutableArray arrayWithCapacity:j.a.size()];
        for (const Json &x : j.a) [a addObject:NSOfJson(x) ?: [NSNull null]];
        return a;
    }
    case Json::Object: {
        NSMutableDictionary *d = [NSMutableDictionary dictionaryWithCapacity:j.o.size()];
        for (const auto &kv : j.o) {
            id v = NSOfJson(kv.second);
            if (v) d[NS(kv.first)] = v;
        }
        return d;
    }
    }
    return nil;
}

// Foundation -> Json (NSNumber booleans stay booleans; NSData is read as floats; anything else is null)
Json JsonOfNS(id obj) {
    if (!obj || obj == [NSNull null]) return Json();
    if ([obj isKindOfClass:[NSString class]]) return Json::Str_(StrOf(obj));
    if ([obj isKindOfClass:[NSNumber class]]) {
        if (CFGetTypeID((__bridge CFTypeRef)obj) == CFBooleanGetTypeID()) return Json::Bool_([obj boolValue]);
        return Json::Num_([obj doubleValue]);
    }
    if ([obj isKindOfClass:[NSArray class]]) {
        Json a = Json::Arr();
        for (id x in (NSArray *)obj) a.push(JsonOfNS(x));
        return a;
    }
    if ([obj isKindOfClass:[NSDictionary class]]) {
        Json d = Json::Obj();
        NSDictionary *dict = obj;
        for (id k in dict)
            if ([k isKindOfClass:[NSString class]]) d.set(StrOf(k).c_str(), JsonOfNS(dict[k]));
        return d;
    }
    if ([obj isKindOfClass:[NSData class]]) {
        NSData *data = obj;
        std::vector<float> v(data.length / sizeof(float));
        if (!v.empty()) memcpy(v.data(), data.bytes, v.size() * sizeof(float));
        return Json::FloatsOf(std::move(v));
    }
    return Json();
}
