# Android

On Android the engine runs with Vulkan, the only render system it reports, and the project
is packaged inside the APK's `assets/`. Two things behave differently from desktop: reading
project files, and the app going to the background.

## Reading project files from the APK

Files inside the APK aren't on the filesystem. They're read through the `AAssetManager`, so
any reader that calls `std::fstream`, `fopen` or `sf_open` directly fails on them. These
readers handle the APK:

| Reader | How |
|---|---|
| Ogre resource locations (`OgreResources.cfg`, HLMS, fonts) | Ogre's APK archive |
| Setup files, JSON, XML and text helpers (`FileSystemHelper`) | `AAssetManager` |
| `SimpleFileParser` line reader | `sds::fstreamApk` over the `AAssetManager` |
| Squirrel `File` class, read modes | Falls back to the APK when the file isn't on disk. The handle is read-only. |
| Audio buffers and `_audio.newStream` (`AudioFile::open`) | Falls back to an `sf_open_virtual` reader over an `AAsset` |
| Video (`SDL_IOFromFile`) | SDL's own APK fallback |

Readers that still only see the filesystem: `XMLDocumentUserData` (`LoadFile`),
`TestNamespace` and `ScriptDebugger`. Writes always go to the filesystem: use `user://`.

`_resources.resourceModifiedTime` returns `0` for a resource inside the APK, as there's no
file timestamp. To test whether a resource exists, use
`_resources.findGroupContainingResource(name)` instead.

## Backgrounding and the render surface

Android destroys the window's surface when the app goes to the background, and makes a new
one when it returns. `SDL3Window` hands the Vulkan window `setNativeWindow(nullptr)` on
`SDL_EVENT_WILL_ENTER_BACKGROUND` and the new `ANativeWindow` on
`SDL_EVENT_DID_ENTER_FOREGROUND`. `Base` skips rendering while
`Window::isRenderSurfaceAvailable()` is false.

SDL doesn't make Android wait for a Vulkan app before destroying the surface, so the surface
can disappear part way through a frame. Ogre then throws `RenderingAPIException`
(`VK_ERROR_SURFACE_LOST_KHR`). On Android `Base::_renderFrame` catches it, skips the frame and
calls `Window::notifyRenderSurfaceLost()`, which releases the surface the same way. Releasing
also removes the window from Ogre's pending-swap list. If it stayed there, the first frame
after returning would present it a second time and hit Ogre's
`SwapchainPendingSwap` assert.

This works around Ogre-Next 3.0. Ogre-Next master adds a way to avoid the race:
`VulkanAndroidWindow::requestNativeWindowChange()`, which can be called from another thread,
stops Ogre acquiring or rebuilding the swapchain until the render thread calls
`flushQueuedNativeWindowChanges()`. It only helps if it's called from Android's
surface-destroyed callback before that returns. SDL3 runs that callback internally and gives
the engine no hook into it.

## Known gaps

- Touch and GUI coordinates are divided by a fixed `COORD_MODIFIER` of 2
  (`SDL3Window.cpp`), not derived from the display density.
- The debug server isn't built for Android: CMake turns it off for mobile, and the video
  recorder needs FFmpeg, which the Android dependencies don't include.
- avBuild builds no Android static library for the imgui plugin.
