/* Mac only: the two windows of the first start, in which the player shows where the files of the game are; the same two functions as pick.c for Windows */
#import <AppKit/AppKit.h>

static void front(void) { [NSApplication sharedApplication]; [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular]; [NSApp activateIgnoringOtherApps:YES]; }
static NSModalResponse tell(const char *title, const char *text, bool cancel)
{
    NSAlert *a = [[NSAlert alloc] init]; NSString *all = [NSString stringWithUTF8String:text]; front();
    a.messageText = [NSString stringWithUTF8String:title]; a.informativeText = all;
    [a addButtonWithTitle:@"OK"]; if (cancel) [a addButtonWithTitle:[[NSBundle bundleForClass:[NSApplication class]] localizedStringForKey:@"Cancel" value:@"Cancel" table:@"Common"]];
    return [a runModal];
}
void pick_say(const char *title, const char *text) { @autoreleasepool { tell(title, text, false); } }
int pick_files(const char *title, const char *text, const char *ask, char *buf, size_t size, const char **file, int max)
{
    @autoreleasepool {
        if (tell(title, text, true) != NSAlertFirstButtonReturn) return 0;
        NSOpenPanel *p = [NSOpenPanel openPanel]; int n = 0; size_t at = 0;
        p.canChooseFiles = YES; p.canChooseDirectories = YES; p.allowsMultipleSelection = YES; p.message = [NSString stringWithUTF8String:ask];
        if ([p runModal] != NSModalResponseOK) return 0;
        for (NSURL *u in p.URLs) { const char *s = u.path.UTF8String; const size_t k = strlen(s) + 1; if (n >= max || at + k > size) break; memcpy(buf + at, s, k); file[n++] = buf + at; at += k; }
        return n;
    }
}

/* for wan.c, called in a thread of its own: one POST, the status, 0 = no answer */
int hg_https(const char *url, const char *body, char *out, int size)
{
    @autoreleasepool {
        NSMutableURLRequest *r = [NSMutableURLRequest requestWithURL:[NSURL URLWithString:@(url)] cachePolicy:NSURLRequestReloadIgnoringLocalCacheData timeoutInterval:10];
        r.HTTPMethod = @"POST"; r.HTTPBody = [NSData dataWithBytes:body length:strlen(body)]; [r setValue:@"application/x-www-form-urlencoded" forHTTPHeaderField:@"Content-Type"]; [r setValue:@"SuperHiredGuns" forHTTPHeaderField:@"User-Agent"];
        __block int st = 0; __block NSData *got = nil; dispatch_semaphore_t done = dispatch_semaphore_create(0);
        NSURLSession *s = [NSURLSession sessionWithConfiguration:[NSURLSessionConfiguration ephemeralSessionConfiguration]];
        [[s dataTaskWithRequest:r completionHandler:^(NSData *d, NSURLResponse *q, NSError *e) { if (!e) { st = (int)[(NSHTTPURLResponse *)q statusCode]; got = [d copy]; } dispatch_semaphore_signal(done); }] resume];
        if (dispatch_semaphore_wait(done, dispatch_time(DISPATCH_TIME_NOW, 12 * NSEC_PER_SEC)) != 0) { [s invalidateAndCancel]; out[0] = 0; return 0; }
        [s finishTasksAndInvalidate];
        const int n = (int)got.length < size - 1 ? (int)got.length : size - 1; if (n > 0) memcpy(out, got.bytes, n);
        out[n > 0 ? n : 0] = 0; return st;
    }
}
