#include "platform/phone.hpp"

#include "base/log.hpp"

#include <SDL3/SDL.h>

#import <Photos/Photos.h>
#import <UIKit/UIKit.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <memory>
#include <system_error>

namespace {

NSString* const kDiscKey = @"disc";
NSURL* g_disc = nil; // open for reading as long as the app runs

UIViewController* top_controller(SDL_Window* window)
{
    UIWindow* const ui = (__bridge UIWindow*)SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_UIKIT_WINDOW_POINTER, nullptr);
    UIViewController* top = ui.rootViewController;
    while (top.presentedViewController && !top.presentedViewController.isBeingDismissed) top = top.presentedViewController;
    return top;
}

// Lets the system work until `done`.
template <typename Done> void wait_until(Done done)
{
    while (!done()) {
        SDL_PumpEvents();
        SDL_Delay(10);
    }
}

void use_disc(NSURL* url)
{
    if (g_disc) [g_disc stopAccessingSecurityScopedResource];
    g_disc = url;
    if (url) [url startAccessingSecurityScopedResource]; // NO for a file of our own folder, which needs none
}

} // namespace

@interface TxrdDiscPicker : NSObject <UIDocumentPickerDelegate>
@property(nonatomic) BOOL done;
@property(nonatomic, strong) NSURL* url;
@end

@implementation TxrdDiscPicker
- (void)documentPicker:(UIDocumentPickerViewController*)controller didPickDocumentsAtURLs:(NSArray<NSURL*>*)urls
{
    self.url = urls.firstObject;
    self.done = YES;
}
- (void)documentPickerWasCancelled:(UIDocumentPickerViewController*)controller
{
    self.done = YES;
}
@end

namespace txrd2r {

std::filesystem::path phone_folder()
{
    NSURL* const url = [NSFileManager.defaultManager URLsForDirectory:NSDocumentDirectory inDomains:NSUserDomainMask].firstObject;
    return url.fileSystemRepresentation;
}

std::filesystem::path phone_disc()
{
    if (NSData* const mark = [NSUserDefaults.standardUserDefaults dataForKey:kDiscKey]) {
        BOOL stale = NO;
        NSError* error = nil;
        NSURL* const url = [NSURL URLByResolvingBookmarkData:mark options:0 relativeToURL:nil bookmarkDataIsStale:&stale error:&error];
        if (url) {
            use_disc(url);
            if (stale) keep_phone_disc();
            if ([NSFileManager.defaultManager isReadableFileAtPath:url.path]) return url.fileSystemRepresentation;
        }
        TXRD2R_LOG_INFO("the disc image of the last time is gone");
        use_disc(nil);
    }
    std::error_code ec;
    for (const auto& file : std::filesystem::directory_iterator(phone_folder(), ec)) {
        std::string kind = file.path().extension().string();
        std::ranges::transform(kind, kind.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (kind == ".iso") return file.path();
    }
    return {};
}

std::filesystem::path pick_phone_disc(SDL_Window* window, const std::string& reason)
{
    std::string why = reason;
    for (;;) {
        const auto answered = std::make_shared<bool>(false); // for a block and a lambda, which can't share a __block variable
        UIAlertController* const alert = [UIAlertController alertControllerWithTitle:@"Tokyo Xtreme Racer: Drift 2"
                                                                             message:[NSString stringWithUTF8String:why.c_str()]
                                                                      preferredStyle:UIAlertControllerStyleAlert];
        [alert addAction:[UIAlertAction actionWithTitle:@"Choose disc image"
                                                  style:UIAlertActionStyleDefault
                                                handler:^(UIAlertAction*) { *answered = true; }]];
        wait_until([&] { return top_controller(window) != nil; });
        [top_controller(window) presentViewController:alert animated:YES completion:nil];
        wait_until([&] { return *answered && alert.presentingViewController == nil; });

        // An .iso has a type of its own on most systems; the plain ones are there for files whose type isn't known.
        NSMutableArray<UTType*>* const types = [NSMutableArray arrayWithObjects:UTTypeDiskImage, UTTypeData, nil];
        if (UTType* const iso = [UTType typeWithFilenameExtension:@"iso"]) [types insertObject:iso atIndex:0];
        TxrdDiscPicker* const answer = [TxrdDiscPicker new];
        UIDocumentPickerViewController* const picker = [[UIDocumentPickerViewController alloc] initForOpeningContentTypes:types asCopy:NO];
        picker.delegate = answer;
        picker.allowsMultipleSelection = NO;
        picker.modalPresentationStyle = UIModalPresentationFullScreen; // it can't be swiped away without an answer
        [top_controller(window) presentViewController:picker animated:YES completion:nil];
        wait_until([&] { return answer.done && picker.presentingViewController == nil; });
        if (answer.url) {
            use_disc(answer.url);
            return answer.url.fileSystemRepresentation;
        }
        why = reason;
    }
}

void keep_phone_disc()
{
    if (!g_disc) return;
    NSError* error = nil;
    NSData* const mark = [g_disc bookmarkDataWithOptions:NSURLBookmarkCreationMinimalBookmark includingResourceValuesForKeys:nil relativeToURL:nil error:&error];
    if (mark) [NSUserDefaults.standardUserDefaults setObject:mark forKey:kDiscKey];
    else TXRD2R_LOG_ERROR("the disc image can't be remembered: %s", error.localizedDescription.UTF8String);
}

void forget_phone_disc()
{
    [NSUserDefaults.standardUserDefaults removeObjectForKey:kDiscKey];
    use_disc(nil);
}

namespace {
std::atomic<PhonePhoto> g_photo{PhonePhoto::Added};
}

void phone_add_photo(const std::filesystem::path& file)
{
    g_photo = PhonePhoto::Waiting;
    NSURL* const url = [NSURL fileURLWithPath:@(file.c_str())];
    [PHPhotoLibrary requestAuthorizationForAccessLevel:PHAccessLevelAddOnly
                                               handler:^(PHAuthorizationStatus status) {
                                                   if (status != PHAuthorizationStatusAuthorized && status != PHAuthorizationStatusLimited) {
                                                       g_photo = PhonePhoto::Refused;
                                                       return;
                                                   }
                                                   [PHPhotoLibrary.sharedPhotoLibrary performChanges:^{
                                                       [PHAssetChangeRequest creationRequestForAssetFromImageAtFileURL:url];
                                                   }
                                                       completionHandler:^(BOOL done, NSError* error) {
                                                           if (done) [NSFileManager.defaultManager removeItemAtURL:url error:nil];
                                                           else TXRD2R_LOG_ERROR("photos: %s", error ? error.localizedDescription.UTF8String : "unknown");
                                                           g_photo = done ? PhonePhoto::Added : PhonePhoto::Refused;
                                                       }];
                                               }];
}

PhonePhoto phone_photo_answer() { return g_photo; }

} // namespace txrd2r
