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
