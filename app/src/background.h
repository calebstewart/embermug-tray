#ifndef BACKGROUND_H
#define BACKGROUND_H

/**
 * @file background.h
 * @brief Running with no window, as the desktop portal sees it.
 */

class QObject;

namespace Background {

/**
 * @brief Whether the app runs in a sandbox the portals recognise.
 * @return True in a Flatpak, or a sandbox that presents itself as one (NixPak).
 */
[[nodiscard]] bool isSandboxed();

/**
 * @brief Tell the desktop portal that the app runs in the background.
 *
 * The portal watches sandboxed apps and asks the user about one with no
 * window, unless it asked for this first. Call it once, at startup. It does
 * not ask for autostart, and returns at once: a failure is only logged.
 * @param parent Owns the pending call.
 */
void request(QObject *parent);

} // namespace Background

#endif // BACKGROUND_H
