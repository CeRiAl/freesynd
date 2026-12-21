#import <Cocoa/Cocoa.h>
#include <string>

std::string chooseDataFolder(bool korean, bool retry) {
    @autoreleasepool {
        [NSApplication sharedApplication];
        [NSApp activateIgnoringOtherApps:YES];
        NSOpenPanel *panel = [NSOpenPanel openPanel];
        panel.canChooseDirectories = YES;
        panel.canChooseFiles = NO;
        panel.allowsMultipleSelection = NO;
        panel.title = @"FreeSynd";
        panel.prompt = korean ? @"폴더 선택" : @"Select folder";
        if (korean) {
            panel.message = retry
                ? @"선택한 폴더의 파일이 없거나 버전이 맞지 않습니다. Syndicate 정식판의 DATA 폴더를 다시 선택하세요."
                : @"게임 데이터를 확인할 수 없습니다. Syndicate 원작 정식판의 DATA 폴더를 선택하세요. 데모판은 지원하지 않습니다.";
        } else {
            panel.message = retry
                ? @"Files are missing or incompatible. Choose the original Syndicate DATA folder again."
                : @"Game data unavailable. Choose the DATA folder from the original full version of Syndicate. The demo is unsupported.";
        }
        if ([panel runModal] == NSModalResponseOK)
            return std::string(panel.URL.fileSystemRepresentation);
        return std::string();
    }
}
