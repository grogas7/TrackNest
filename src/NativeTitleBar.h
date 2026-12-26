#pragma once

/** Asks Windows to draw the title bar dark. Does nothing on other platforms.
    @param nativeWindow  the result of ComponentPeer::getNativeHandle()
*/
void useDarkTitleBar (void* nativeWindow);
