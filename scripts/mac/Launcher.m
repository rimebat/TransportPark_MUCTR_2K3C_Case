#import <Cocoa/Cocoa.h>

static NSString *const address = @"http://127.0.0.1:8765";

@interface Launcher : NSObject <NSApplicationDelegate>
@property(strong) NSWindow *window;
@property(strong) NSButton *start, *tests;
@property(strong) NSTextField *status, *result;
@property(strong) NSTextView *log;
@property(strong) NSURL *root;
@property(strong) NSTask *server, *worker;
@property BOOL busy;
@end

@implementation Launcher
- (NSTextField *)label:(NSString *)text frame:(NSRect)frame size:(CGFloat)pt bold:(BOOL)bold {
    NSTextField *l = [NSTextField labelWithString:text];
    l.frame=frame;
    l.font=[NSFont systemFontOfSize:pt weight:bold?NSFontWeightBold:NSFontWeightRegular];
    if(!bold) l.textColor=NSColor.secondaryLabelColor;
    [self.window.contentView addSubview:l];
    return l;
}
- (NSButton *)button:(NSString *)title x:(CGFloat)x y:(CGFloat)y width:(CGFloat)w action:(SEL)action {
    NSButton *b=[NSButton buttonWithTitle:title target:self action:action];
    b.frame=NSMakeRect(x,y,w,38);
    b.controlSize=NSControlSizeLarge;
    [self.window.contentView addSubview:b];
    return b;
}
- (void)applicationDidFinishLaunching:(NSNotification *)note {
    self.root=NSBundle.mainBundle.bundleURL.URLByDeletingLastPathComponent;
    self.window=[[NSWindow alloc] initWithContentRect:NSMakeRect(0,0,544,408)
        styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskMiniaturizable
        backing:NSBackingStoreBuffered defer:NO];
    self.window.title=@"Вектор  ·  Транспортный парк";
    self.window.releasedWhenClosed=NO;
    NSMenu *menu=[NSMenu new], *appMenu=[NSMenu new];
    NSMenuItem *appItem=[menu addItemWithTitle:@"Вектор" action:NULL keyEquivalent:@""];
    appItem.submenu=appMenu;
    [appMenu addItemWithTitle:@"Скрыть Вектор" action:@selector(hide:) keyEquivalent:@"h"];
    [appMenu addItemWithTitle:@"Завершить Вектор" action:@selector(terminate:) keyEquivalent:@"q"];
    NSApp.mainMenu=menu;
    NSImageView *icon=[NSImageView imageViewWithImage:NSApp.applicationIconImage];
    icon.frame=NSMakeRect(18,325,63,63);
    [self.window.contentView addSubview:icon];
    [self label:@"Диспетчерская" frame:NSMakeRect(91,352,400,29) size:22 bold:YES];
    self.status=[self label:@"Подготовка проекта…" frame:NSMakeRect(92,328,428,20) size:13 bold:NO];
    self.start=[self button:@"Открыть диспетчерскую" x:21 y:271 width:287 action:@selector(open:)];
    self.start.keyEquivalent=@"\r";
    self.tests=[self button:@"Запустить тесты" x:312 y:271 width:211 action:@selector(check:)];
    self.result=[self label:@"Сборка" frame:NSMakeRect(26,231,492,22) size:14 bold:YES];
    NSScrollView *scroll=[[NSScrollView alloc] initWithFrame:NSMakeRect(26,86,492,139)];
    scroll.hasVerticalScroller=YES;
    scroll.borderType=NSBezelBorder;
    self.log=[[NSTextView alloc] initWithFrame:scroll.contentView.bounds];
    self.log.editable=NO;
    self.log.font=[NSFont monospacedSystemFontOfSize:11 weight:NSFontWeightRegular];
    self.log.textContainerInset=NSMakeSize(7,6);
    self.log.autoresizingMask=NSViewWidthSizable;
    scroll.documentView=self.log;
    [self.window.contentView addSubview:scroll];
    NSButton *reportButton = [self button:@"Отчёт PDF" x:21 y:36 width:245 action:@selector(report:)];
    NSButton *talkButton = [self button:@"Речи команды" x:278 y:36 width:245 action:@selector(talks:)];
    reportButton.enabled = [[self.root URLByAppendingPathComponent:@"docs/TransportPark.pdf"] checkResourceIsReachableAndReturnError:nil];
    talkButton.enabled = [[self.root URLByAppendingPathComponent:@"docs/Defense-7.pdf"] checkResourceIsReachableAndReturnError:nil];
    [self label:@"Чтобы остановить свой сервер, завершите «Вектор» через ⌘Q." frame:NSMakeRect(27,11,490,20) size:12 bold:NO];
    [self.window center];
    [self.window makeKeyAndOrderFront:nil];
    [NSApp activateIgnoringOtherApps:YES];
    [self open:nil];
}
- (void)document:(NSString *)name {
    NSURL *path=[self.root URLByAppendingPathComponent:name];
    if(![NSWorkspace.sharedWorkspace openURL:path]) self.log.string=path.path;
}
- (void)report:(id)sender { [self document:@"docs/TransportPark.pdf"]; }
- (void)talks:(id)sender { [self document:@"docs/Defense-7.pdf"]; }
- (NSTask *)task:(NSArray<NSString *> *)args {
    NSTask *task=[NSTask new];
    task.currentDirectoryURL=self.root;
    task.executableURL=[NSURL fileURLWithPath:@"/usr/bin/env"];
    task.arguments=args;
    NSMutableDictionary *env=[NSProcessInfo.processInfo.environment mutableCopy];
    env[@"PATH"]=@"/opt/homebrew/bin:/usr/local/bin:/Library/Frameworks/Python.framework/Versions/Current/bin:/Applications/CMake.app/Contents/bin:/usr/bin:/bin:/usr/sbin:/sbin";
    env[@"PYTHONUTF8"]=@"1";
    task.environment=env;
    task.standardInput=NSFileHandle.fileHandleWithNullDevice;
    return task;
}
- (void)setWorking:(BOOL)value {
    self.busy=value;
    self.start.enabled=!value;
    self.tests.enabled=!value;
}
- (void)build:(BOOL)testing {
    if(self.busy) return;
    [self setWorking:YES];
    self.result.stringValue=testing?@"Проверка проекта":@"Сборка проекта";
    self.log.string=@"CMake  ·  Подготовка модулей C++17…";
    NSMutableArray *steps=[@[@[@"cmake",@"-S",@".",@"-B",@"build-show",@"-DCMAKE_BUILD_TYPE=Release"],
          @[@"cmake",@"--build",@"build-show",@"--parallel"]] mutableCopy];
    if(testing) [steps addObject:@[@"ctest",@"--test-dir",@"build-show",@"--output-on-failure"]];
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0), ^{
        BOOL ok=YES;
        NSString *output=@"";
        for(NSArray *args in steps){
            NSTask *t=[self task:args];
            self.worker=t;
            NSPipe *pipe=[NSPipe pipe];
            t.standardOutput=pipe; t.standardError=pipe;
            NSError *err=nil;
            if(![t launchAndReturnError:&err]){ output=err.localizedDescription;ok=NO;break; }
            NSData *data=[pipe.fileHandleForReading readDataToEndOfFile];
            [t waitUntilExit];
            output=[[NSString alloc] initWithData:data encoding:NSUTF8StringEncoding] ?: @"Проверьте установку CMake и компилятора C++.";
            if(t.terminationStatus!=0){ok=NO;break;}
        }
        dispatch_async(dispatch_get_main_queue(), ^{
            [self setWorking:NO];
            self.worker=nil;
            self.log.string=output;
            if(!ok){
                self.result.stringValue=@"Ошибка. Подробности ниже";
                if(!self.server.running)self.status.stringValue=@"Проверьте CMake, Python и компилятор C++17.";
            } else if(testing) {
                self.result.stringValue=@"Все доступные группы тестов пройдены";
            } else {
                self.result.stringValue=@"Сборка завершена";
                [self startServer];
            }
            [self.log scrollRangeToVisible:NSMakeRange(self.log.string.length,0)];
        });
    });
}
- (void)startServer {
    self.status.stringValue=@"Запуск локального сервера…";
    NSTask *t=[self task:@[@"python3",@"-B",@"scripts/dispatch.py",@"--open",@"--quiet"]];
    self.server=t;
    NSPipe *pipe=[NSPipe pipe];
    t.standardOutput=NSFileHandle.fileHandleWithNullDevice;
    t.standardError=pipe;
    __weak Launcher *weakSelf=self;
    pipe.fileHandleForReading.readabilityHandler=^(NSFileHandle *handle){
        NSData *bytes=handle.availableData;
        if(!bytes.length){handle.readabilityHandler=nil;return;}
        NSString *error=[[NSString alloc] initWithData:bytes encoding:NSUTF8StringEncoding];
        dispatch_async(dispatch_get_main_queue(), ^{ if(error.length) weakSelf.log.string=error; });
    };
    t.terminationHandler=^(NSTask *task){
        dispatch_async(dispatch_get_main_queue(), ^{
            if(weakSelf.server!=task)return;
            weakSelf.status.stringValue=task.terminationStatus==0 ?
                @"Открыта уже запущенная диспетчерская" : @"Сервер остановлен. Нажмите «Открыть диспетчерскую».";
        });
    };
    NSError *err=nil;
    if(![t launchAndReturnError:&err]){
        self.log.string=err.localizedDescription;
        self.status.stringValue=@"Не удалось запустить сервер";
    } else self.status.stringValue=address;
}
- (void)open:(id)sender {
    if(self.server.running) [NSWorkspace.sharedWorkspace openURL:[NSURL URLWithString:address]];
    else [self build:NO];
}
- (void)check:(id)sender { [self build:YES]; }
- (BOOL)applicationShouldHandleReopen:(NSApplication *)app hasVisibleWindows:(BOOL)visible {
    [self.window makeKeyAndOrderFront:nil];return YES;
}
- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)app {return YES;}
- (void)applicationWillTerminate:(NSNotification *)note {
    if(self.server.running)[self.server terminate];
    if(self.worker.running)[self.worker terminate];
}
@end
int main(void){
    @autoreleasepool {
        NSApplication *app=NSApplication.sharedApplication;
        Launcher *delegate=[Launcher new];
        app.delegate=delegate;
        [app run];
    }
    return 0;
}
