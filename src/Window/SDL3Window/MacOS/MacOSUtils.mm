#include "MacOSUtils.h"

#ifdef TARGET_APPLE_IPHONE
    #import <UIKit/UIKit.h>
    #include "Windowing/iOS/OgreMetalView.h"
#else
    #import <AppKit/NSWindow.h>
#endif

#include <SDL3/SDL.h>

namespace AV
{

    #ifdef TARGET_APPLE_IPHONE
    static UIWindow* _getUIWindow(SDL_Window* window){
        return (__bridge UIWindow*)SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_UIKIT_WINDOW_POINTER, nullptr);
    }
    #endif

    unsigned long WindowContentViewHandle(SDL_Window* window)
    {
        #ifndef TARGET_APPLE_IPHONE
        NSWindow *nsWindow = (__bridge NSWindow*)SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr);
        NSView *view = [nsWindow contentView];
        return (unsigned long)view;
        #endif

        return 0;
    }

    std::string GetApplicationSupportDirectory(){
        NSFileManager* manager = [NSFileManager defaultManager];
        NSArray* possibleURLs = [manager URLsForDirectory:NSApplicationSupportDirectory inDomains:NSUserDomainMask];
        if([possibleURLs count] <= 0){
            return "";
        }

        return [[[possibleURLs firstObject] path] UTF8String];
    }

    void AssignViewToSDLWindow(SDL_Window* window, Ogre::Window* win)
    {
        #ifdef TARGET_APPLE_IPHONE
        UIWindow * appWindow = _getUIWindow(window);
        UIViewController * rootViewController = appWindow.rootViewController;
        UIView * myView = [appWindow.subviews objectAtIndex:0];
        myView.opaque = NO;
        myView.alpha = 0.05;
        myView.userInteractionEnabled = YES;
        //Maybe destroy the view once it's been removed.

        void *uiViewPtr = 0;
        win->getCustomAttribute("UIView", &uiViewPtr);
        UIView *uiView = CFBridgingRelease(uiViewPtr);
        [uiView removeFromSuperview];
        UIViewController *myViewController = [[UIViewController alloc] init];
        myViewController.view = uiView;
        [appWindow addSubview: uiView];

        [appWindow sendSubviewToBack:uiView];
        [rootViewController addChildViewController:myViewController];

        OgreMetalView* metalView = static_cast<OgreMetalView*>(uiView);
        metalView.layerSizeDidUpdate = YES;
        #endif
    }

    NativeScreenSafeInsets GetScreenSafeAreaInsets(SDL_Window* window){
        NativeScreenSafeInsets insets;
        #ifdef TARGET_APPLE_IPHONE
        UIWindow * appWindow = _getUIWindow(window);
        UIEdgeInsets edgeInsets = appWindow.safeAreaInsets;
        insets.left = edgeInsets.left;
        insets.top = edgeInsets.top;
        insets.bottom = edgeInsets.bottom;
        insets.right = edgeInsets.right;
        #endif

        return insets;
    }

}

