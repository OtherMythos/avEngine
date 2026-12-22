#pragma once

#include <string>

#include "OgreWindow.h"

struct SDL_Window;

namespace AV{

    /**
     Get the window handle of an SDL cocoa window.

     @return
     A variable representing a pointer to the window. Pass that into ogre.
     */
    extern unsigned long WindowContentViewHandle(SDL_Window* window);

    /**
     Setup an SDL window with the correct ogre view.
     */
    void AssignViewToSDLWindow(SDL_Window* window, Ogre::Window* win);


    std::string GetApplicationSupportDirectory();

    struct NativeScreenSafeInsets{
        float left, right, top, bottom;
    };
    NativeScreenSafeInsets GetScreenSafeAreaInsets(SDL_Window* window);
}
