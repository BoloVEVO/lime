#include "SDLInputThread.h"
#include "SDLApplication.h"
#if (defined(HX_WINDOWS) && !defined(HX_WINRT)) || (defined(HX_MACOS) && !defined(IPHONE) && !defined(APPLETV))
#include <deque>
#include <map>
#endif
#if defined(HX_MACOS) && !defined(IPHONE) && !defined(APPLETV)
#include <ApplicationServices/ApplicationServices.h>
#include <CoreFoundation/CoreFoundation.h>
#include <unistd.h>
#include "../../../lib/sdl/src/events/scancodes_darwin.h"
#endif

#if defined(HX_WINDOWS) && !defined(HX_WINRT)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#ifndef VK_OEM_NEC_EQUAL
#define VK_OEM_NEC_EQUAL 0x92
#endif
#ifndef VK_V
#define VK_V 0x56
#endif
#include "../../../lib/sdl/src/events/scancodes_windows.h"

#endif

namespace lime {

Uint32 SDLInputThread::delayMs = 1;

#if (defined(HX_WINDOWS) && !defined(HX_WINRT)) || (defined(HX_MACOS) && !defined(IPHONE) && !defined(APPLETV))
namespace {
	struct PendingInput {
		Uint32 windowID;
		Uint32 type;
		Uint32 scanCode;
		Uint32 tickTimestamp;
		Uint16 modifiers;
		int64_t timestamp;
#if defined(HX_WINDOWS) && !defined(HX_WINRT)
		Uint32 virtualKey;
		Uint32 flags;
#endif
	};

	SDL_mutex* mutex = NULL;
	SDL_sem* ready = NULL;
	SDL_Thread* thread = NULL;
	SDL_atomic_t running;
	std::deque<PendingInput> pending;
	std::map<void*, Uint32> windows;
	bool installed = false;
	Uint64 epoch = 0;
	Uint64 frequency = 0;
#if defined(HX_WINDOWS) && !defined(HX_WINRT)
	HHOOK hook = NULL;
#elif defined(HX_MACOS) && !defined(IPHONE) && !defined(APPLETV)
	SDL_atomic_t focusedWindow;
	CFMachPortRef tap = NULL;
#endif

	int64_t nowNS (Uint64 epoch, Uint64 frequency) {
		const Uint64 counter = SDL_GetPerformanceCounter ();
		if (!frequency || counter < epoch) return 0;
		const Uint64 ticks = counter - epoch;
		return (int64_t)((ticks / frequency) * 1000000000ULL
			+ (Uint64)((long double)(ticks % frequency) * 1000000000.0L / frequency));
	}
#if defined(HX_WINDOWS) && !defined(HX_WINRT)
	LRESULT CALLBACK KeyboardHook (int code, WPARAM message, LPARAM data) {
		if (code == HC_ACTION && (message == WM_KEYDOWN || message == WM_SYSKEYDOWN
			|| message == WM_KEYUP || message == WM_SYSKEYUP)) {
			const KBDLLHOOKSTRUCT* key = reinterpret_cast<const KBDLLHOOKSTRUCT*> (data);
			const int64_t timestamp = nowNS (epoch, frequency);
			const Uint32 tickTimestamp = SDL_GetTicks ();
			Uint16 modifiers = 0;
			if (GetAsyncKeyState(VK_LSHIFT) & 0x8000) modifiers |= KMOD_LSHIFT;
			if (GetAsyncKeyState(VK_RSHIFT) & 0x8000) modifiers |= KMOD_RSHIFT;
			if (GetAsyncKeyState(VK_LCONTROL) & 0x8000) modifiers |= KMOD_LCTRL;
			if (GetAsyncKeyState(VK_RCONTROL) & 0x8000) modifiers |= KMOD_RCTRL;
			if (GetAsyncKeyState(VK_LMENU) & 0x8000) modifiers |= KMOD_LALT;
			if (GetAsyncKeyState(VK_RMENU) & 0x8000) modifiers |= KMOD_RALT;
			if (GetAsyncKeyState(VK_LWIN) & 0x8000) modifiers |= KMOD_LGUI;
			if (GetAsyncKeyState(VK_RWIN) & 0x8000) modifiers |= KMOD_RGUI;
			if (GetKeyState(VK_CAPITAL) & 1) modifiers |= KMOD_CAPS;
			if (GetKeyState(VK_NUMLOCK) & 1) modifiers |= KMOD_NUM;
			HWND foreground = GetForegroundWindow ();
			SDL_LockMutex (mutex);
			std::map<void*, Uint32>::const_iterator found = windows.find ((void*)foreground);
			if (found != windows.end ()) {
				PendingInput input;
				input.windowID = found->second;
				input.type = (message == WM_KEYDOWN || message == WM_SYSKEYDOWN) ? SDL_KEYDOWN : SDL_KEYUP;
				input.scanCode = key->scanCode;
				input.virtualKey = key->vkCode;
				input.flags = key->flags;
				input.timestamp = timestamp;
				input.tickTimestamp = tickTimestamp;
				input.modifiers = modifiers;
				pending.push_back (input);
				SDLApplication::Wake ();
			}
			SDL_UnlockMutex (mutex);
		}
		return CallNextHookEx (NULL, code, message, data);
	}

	// SDL Windows virtual-key mapping, copied from SDL_windowsevents.c.
	static SDL_Scancode VKeytoScancodeFallback(WPARAM vkey)
	{
	    switch (vkey) {
	    case VK_LEFT:
	        return SDL_SCANCODE_LEFT;
	    case VK_UP:
	        return SDL_SCANCODE_UP;
	    case VK_RIGHT:
	        return SDL_SCANCODE_RIGHT;
	    case VK_DOWN:
	        return SDL_SCANCODE_DOWN;
	    case VK_CONTROL:
	        return SDL_SCANCODE_LCTRL;
	    case VK_V:
	        return SDL_SCANCODE_V;

	    default:
	        return SDL_SCANCODE_UNKNOWN;
	    }
	}

	static SDL_Scancode VKeytoScancode(WPARAM vkey)
	{
	    switch (vkey) {
	    case VK_BACK:
	        return SDL_SCANCODE_BACKSPACE;
	    case VK_CAPITAL:
	        return SDL_SCANCODE_CAPSLOCK;

	    case VK_MODECHANGE:
	        return SDL_SCANCODE_MODE;
	    case VK_SELECT:
	        return SDL_SCANCODE_SELECT;
	    case VK_EXECUTE:
	        return SDL_SCANCODE_EXECUTE;
	    case VK_HELP:
	        return SDL_SCANCODE_HELP;
	    case VK_PAUSE:
	        return SDL_SCANCODE_PAUSE;
	    case VK_NUMLOCK:
	        return SDL_SCANCODE_NUMLOCKCLEAR;

	    case VK_F13:
	        return SDL_SCANCODE_F13;
	    case VK_F14:
	        return SDL_SCANCODE_F14;
	    case VK_F15:
	        return SDL_SCANCODE_F15;
	    case VK_F16:
	        return SDL_SCANCODE_F16;
	    case VK_F17:
	        return SDL_SCANCODE_F17;
	    case VK_F18:
	        return SDL_SCANCODE_F18;
	    case VK_F19:
	        return SDL_SCANCODE_F19;
	    case VK_F20:
	        return SDL_SCANCODE_F20;
	    case VK_F21:
	        return SDL_SCANCODE_F21;
	    case VK_F22:
	        return SDL_SCANCODE_F22;
	    case VK_F23:
	        return SDL_SCANCODE_F23;
	    case VK_F24:
	        return SDL_SCANCODE_F24;

	    case VK_OEM_NEC_EQUAL:
	        return SDL_SCANCODE_KP_EQUALS;
	    case VK_BROWSER_BACK:
	        return SDL_SCANCODE_AC_BACK;
	    case VK_BROWSER_FORWARD:
	        return SDL_SCANCODE_AC_FORWARD;
	    case VK_BROWSER_REFRESH:
	        return SDL_SCANCODE_AC_REFRESH;
	    case VK_BROWSER_STOP:
	        return SDL_SCANCODE_AC_STOP;
	    case VK_BROWSER_SEARCH:
	        return SDL_SCANCODE_AC_SEARCH;
	    case VK_BROWSER_FAVORITES:
	        return SDL_SCANCODE_AC_BOOKMARKS;
	    case VK_BROWSER_HOME:
	        return SDL_SCANCODE_AC_HOME;
	    case VK_VOLUME_MUTE:
	        return SDL_SCANCODE_MUTE;
	    case VK_VOLUME_DOWN:
	        return SDL_SCANCODE_VOLUMEDOWN;
	    case VK_VOLUME_UP:
	        return SDL_SCANCODE_VOLUMEUP;

	    case VK_MEDIA_NEXT_TRACK:
	        return SDL_SCANCODE_AUDIONEXT;
	    case VK_MEDIA_PREV_TRACK:
	        return SDL_SCANCODE_AUDIOPREV;
	    case VK_MEDIA_STOP:
	        return SDL_SCANCODE_AUDIOSTOP;
	    case VK_MEDIA_PLAY_PAUSE:
	        return SDL_SCANCODE_AUDIOPLAY;
	    case VK_LAUNCH_MAIL:
	        return SDL_SCANCODE_MAIL;
	    case VK_LAUNCH_MEDIA_SELECT:
	        return SDL_SCANCODE_MEDIASELECT;

	    case VK_OEM_102:
	        return SDL_SCANCODE_NONUSBACKSLASH;

	    case VK_ATTN:
	        return SDL_SCANCODE_SYSREQ;
	    case VK_CRSEL:
	        return SDL_SCANCODE_CRSEL;
	    case VK_EXSEL:
	        return SDL_SCANCODE_EXSEL;
	    case VK_OEM_CLEAR:
	        return SDL_SCANCODE_CLEAR;

	    case VK_LAUNCH_APP1:
	        return SDL_SCANCODE_APP1;
	    case VK_LAUNCH_APP2:
	        return SDL_SCANCODE_APP2;

	    default:
	        return SDL_SCANCODE_UNKNOWN;
	    }
	}


	SDL_Scancode TranslateScanCode (DWORD scan, DWORD flags, DWORD virtualKey) {
		SDL_Scancode result = VKeytoScancode (virtualKey);
		if (result != SDL_SCANCODE_UNKNOWN) return result;
		if (scan >= SDL_arraysize (windows_scancode_table)) return VKeytoScancodeFallback (virtualKey);
		result = windows_scancode_table[scan];
		if (flags & LLKHF_EXTENDED) {
			switch (result) {
				case SDL_SCANCODE_RETURN: return SDL_SCANCODE_KP_ENTER;
				case SDL_SCANCODE_LALT: return SDL_SCANCODE_RALT;
				case SDL_SCANCODE_LCTRL: return SDL_SCANCODE_RCTRL;
				case SDL_SCANCODE_SLASH: return SDL_SCANCODE_KP_DIVIDE;
				case SDL_SCANCODE_CAPSLOCK: return SDL_SCANCODE_KP_PLUS;
				default: break;
			}
		} else {
			switch (result) {
				case SDL_SCANCODE_HOME: return SDL_SCANCODE_KP_7;
				case SDL_SCANCODE_UP: return SDL_SCANCODE_KP_8;
				case SDL_SCANCODE_PAGEUP: return SDL_SCANCODE_KP_9;
				case SDL_SCANCODE_LEFT: return SDL_SCANCODE_KP_4;
				case SDL_SCANCODE_RIGHT: return SDL_SCANCODE_KP_6;
				case SDL_SCANCODE_END: return SDL_SCANCODE_KP_1;
				case SDL_SCANCODE_DOWN: return SDL_SCANCODE_KP_2;
				case SDL_SCANCODE_PAGEDOWN: return SDL_SCANCODE_KP_3;
				case SDL_SCANCODE_INSERT: return SDL_SCANCODE_KP_0;
				case SDL_SCANCODE_DELETE: return SDL_SCANCODE_KP_PERIOD;
				case SDL_SCANCODE_PRINTSCREEN: return SDL_SCANCODE_KP_MULTIPLY;
				default: break;
			}
		}
		return result == SDL_SCANCODE_UNKNOWN ? VKeytoScancodeFallback (virtualKey) : result;
	}
#elif defined(HX_MACOS) && !defined(IPHONE) && !defined(APPLETV)
	Uint16 Modifiers (CGEventFlags flags) {
		Uint16 result = 0;
		if (CGEventSourceKeyState (kCGEventSourceStateCombinedSessionState, 56)) result |= KMOD_LSHIFT;
		if (CGEventSourceKeyState (kCGEventSourceStateCombinedSessionState, 60)) result |= KMOD_RSHIFT;
		if (CGEventSourceKeyState (kCGEventSourceStateCombinedSessionState, 59)) result |= KMOD_LCTRL;
		if (CGEventSourceKeyState (kCGEventSourceStateCombinedSessionState, 62)) result |= KMOD_RCTRL;
		if (CGEventSourceKeyState (kCGEventSourceStateCombinedSessionState, 58)) result |= KMOD_LALT;
		if (CGEventSourceKeyState (kCGEventSourceStateCombinedSessionState, 61)) result |= KMOD_RALT;
		if (CGEventSourceKeyState (kCGEventSourceStateCombinedSessionState, 55)) result |= KMOD_LGUI;
		if (CGEventSourceKeyState (kCGEventSourceStateCombinedSessionState, 54)) result |= KMOD_RGUI;
		if (flags & kCGEventFlagMaskAlphaShift) result |= KMOD_CAPS;
		return result;
	}

	CGEventRef KeyboardTap (CGEventTapProxy, CGEventType type, CGEventRef event, void*) {
		if (type == kCGEventTapDisabledByTimeout || type == kCGEventTapDisabledByUserInput) {
			if (tap) CGEventTapEnable (tap, true);
			return event;
		}
		if (type != kCGEventKeyDown && type != kCGEventKeyUp && type != kCGEventFlagsChanged) return event;
		const int64_t timestamp = nowNS (epoch, frequency);
		// Make sure the key presses are from this app
		if (CGEventGetIntegerValueField (event, kCGEventTargetUnixProcessID) != (int64_t)getpid ()) return event;
		const Uint32 windowID = (Uint32)SDL_AtomicGet (&focusedWindow);
		if (!windowID) return event;
		const int64_t rawScan = CGEventGetIntegerValueField (event, kCGKeyboardEventKeycode);
		if (rawScan < 0 || rawScan >= SDL_arraysize (darwin_scancode_table)) return event;
		Uint32 eventType = type == kCGEventKeyUp ? SDL_KEYUP : SDL_KEYDOWN;
		if (type == kCGEventFlagsChanged) {
			// macOS reports modifier transitions as flagsChanged instead of keyDown/keyUp.
			eventType = CGEventSourceKeyState (kCGEventSourceStateCombinedSessionState, (CGKeyCode)rawScan) ? SDL_KEYDOWN : SDL_KEYUP;
		}
		PendingInput input;
		input.windowID = windowID;
		input.type = eventType;
		input.scanCode = (Uint32)rawScan;
		input.modifiers = Modifiers (CGEventGetFlags (event));
		input.tickTimestamp = SDL_GetTicks ();
		input.timestamp = timestamp;
		SDL_LockMutex (mutex);
		bool registered = false;
		for (std::map<void*, Uint32>::const_iterator it = windows.begin (); it != windows.end (); ++it)
			if (it->second == windowID) { registered = true; break; }
		if (registered) pending.push_back (input);
		SDL_UnlockMutex (mutex);
		if (registered) SDLApplication::Wake ();
		return event;
	}
#endif
}
#endif

bool SDLInputThread::Init (Uint64 startCounter) {
#if (defined(HX_WINDOWS) && !defined(HX_WINRT)) || (defined(HX_MACOS) && !defined(IPHONE) && !defined(APPLETV))
	if (thread) return true;
	mutex = SDL_CreateMutex ();
	ready = SDL_CreateSemaphore (0);
	if (!mutex || !ready) { Kill (); return false; }
	epoch = startCounter; // Same epoch as the main thread's clock
	frequency = SDL_GetPerformanceFrequency ();
	installed = false;
	SDLInputThread::delayMs = 1;
#if defined(HX_MACOS) && !defined(IPHONE) && !defined(APPLETV)
	SDL_AtomicSet (&focusedWindow, 0);
#endif
	SDL_AtomicSet (&running, 1);
	thread = SDL_CreateThread (updateInputThread, "InputThread", NULL);
	if (!thread) { Kill (); return false; }
	SDL_SemWait (ready);
	if (!installed) { Kill (); return false; }
	return true;
#else
	(void)startCounter;
	return false;
#endif
}

int SDLInputThread::updateInputThread (void*) {
#if defined(HX_WINDOWS) && !defined(HX_WINRT)
	MSG message;
	PeekMessage (&message, NULL, 0, 0, PM_NOREMOVE);
    // Hook all windows' keyboard events
    // Check https://learn.microsoft.com/en-us/windows/win32/winmsg/lowlevelkeyboardproc
	hook = SetWindowsHookExW (WH_KEYBOARD_LL, KeyboardHook, GetModuleHandleW (NULL), 0);
	installed = hook != NULL;
	SDL_SemPost (ready);
	while (hook && SDL_AtomicGet (&running)) {
		// Far more accurate? Windows will wake the thread up when a input happens
		// if no input event happens after delayMs ms the thread sleep
		MsgWaitForMultipleObjectsEx (0, NULL, SDLInputThread::delayMs, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
		while (PeekMessage (&message, NULL, 0, 0, PM_REMOVE)) {
			TranslateMessage (&message);
			DispatchMessage (&message);
		}

		/* Should I call SDL_Delay here?
		Since MsgWaitForMultipleObjectsEx does it anyways and interrupts the sleep
		when a key press or release is detected*/
		// SDL_Delay(SDLInputThread::delayMs);
	}
	if (hook) UnhookWindowsHookEx (hook);
	hook = NULL;



	return 0;
#elif defined(HX_MACOS) && !defined(IPHONE) && !defined(APPLETV)

	const CGEventMask keyMask = CGEventMaskBit (kCGEventKeyDown) | CGEventMaskBit (kCGEventKeyUp);

	CFMachPortRef probe = CGEventTapCreate (kCGAnnotatedSessionEventTap, kCGHeadInsertEventTap, kCGEventTapOptionListenOnly, keyMask, KeyboardTap, NULL);
	const bool hasKeyboardTap = probe != NULL;
	if (probe) CFRelease (probe);
	const CGEventMask mask = keyMask | CGEventMaskBit (kCGEventFlagsChanged);
	tap = hasKeyboardTap ? CGEventTapCreate (kCGAnnotatedSessionEventTap, kCGHeadInsertEventTap, kCGEventTapOptionListenOnly, mask, KeyboardTap, NULL) : NULL;
	CFRunLoopSourceRef source = tap ? CFMachPortCreateRunLoopSource (kCFAllocatorDefault, tap, 0) : NULL;
	installed = tap && source;
	if (installed) {
		CFRunLoopAddSource (CFRunLoopGetCurrent (), source, kCFRunLoopDefaultMode);
		CGEventTapEnable (tap, true);
	}
	SDL_SemPost (ready);
	while (installed && SDL_AtomicGet (&running)){
		CFRunLoopRunInMode (kCFRunLoopDefaultMode, (double)SDLInputThread::delayMs / 1000.0, true);
	}
	if (source) { CFRunLoopRemoveSource (CFRunLoopGetCurrent (), source, kCFRunLoopDefaultMode); CFRelease (source); }
	if (tap) { CGEventTapEnable (tap, false); CFRelease (tap); tap = NULL; }

	return 0;
#else
	SDL_Delay(SDLInputThread::delayMs);
	return 0;
#endif
}

void SDLInputThread::RegisterWindow (void* nativeWindow, Uint32 windowID) {
#if (defined(HX_WINDOWS) && !defined(HX_WINRT)) || (defined(HX_MACOS) && !defined(IPHONE) && !defined(APPLETV))
	if (!mutex || !nativeWindow) return;
	SDL_LockMutex (mutex);
	windows[nativeWindow] = windowID;
	SDL_UnlockMutex (mutex);
#else
	(void)nativeWindow;
	(void)windowID;
#endif
}

void SDLInputThread::UnregisterWindow (void* nativeWindow) {
#if (defined(HX_WINDOWS) && !defined(HX_WINRT)) || (defined(HX_MACOS) && !defined(IPHONE) && !defined(APPLETV))
	if (!mutex || !nativeWindow) return;
	SDL_LockMutex (mutex);
#if defined(HX_WINDOWS) && !defined(HX_WINRT)
	windows.erase (nativeWindow);
#else
	std::map<void*, Uint32>::iterator found = windows.find (nativeWindow);
	if (found != windows.end ()) {
		SDL_AtomicCAS (&focusedWindow, (int)found->second, 0);
		windows.erase (found);
	}
#endif
	SDL_UnlockMutex (mutex);
#else
	(void)nativeWindow;
#endif
}

bool SDLInputThread::pushInputs (ThreadedKeyInput* output) {
#if (defined(HX_WINDOWS) && !defined(HX_WINRT)) || (defined(HX_MACOS) && !defined(IPHONE) && !defined(APPLETV))
	if (!mutex || !output) return false;
	SDL_LockMutex (mutex);
	if (pending.empty ()) { SDL_UnlockMutex (mutex); return false; }
	PendingInput input = pending.front ();

	pending.pop_front ();
	SDL_UnlockMutex (mutex);
	SDL_zero (output->event);
	output->event.type = input.type;
	output->event.key.windowID = input.windowID;
	output->event.key.state = input.type == SDL_KEYDOWN ? SDL_PRESSED : SDL_RELEASED;
	output->event.key.timestamp = input.tickTimestamp;
#if defined(HX_WINDOWS) && !defined(HX_WINRT)
	output->event.key.keysym.scancode = TranslateScanCode (input.scanCode, input.flags, input.virtualKey);
	// The low-level hook runs before Windows updates its async key state.
	Uint16 modifiers = input.modifiers;
	Uint16 bit = KMOD_NONE;
	switch (output->event.key.keysym.scancode) {
		case SDL_SCANCODE_LSHIFT: bit = KMOD_LSHIFT; break;
		case SDL_SCANCODE_RSHIFT: bit = KMOD_RSHIFT; break;
		case SDL_SCANCODE_LCTRL: bit = KMOD_LCTRL; break;
		case SDL_SCANCODE_RCTRL: bit = KMOD_RCTRL; break;
		case SDL_SCANCODE_LALT: bit = KMOD_LALT; break;
		case SDL_SCANCODE_RALT: bit = KMOD_RALT; break;
		case SDL_SCANCODE_LGUI: bit = KMOD_LGUI; break;
		case SDL_SCANCODE_RGUI: bit = KMOD_RGUI; break;
		default: break;
	}
	if (input.type == SDL_KEYDOWN) modifiers |= bit;
	else modifiers &= ~bit;
	output->event.key.keysym.mod = modifiers;
#else
	output->event.key.keysym.scancode = darwin_scancode_table[input.scanCode];
	output->event.key.keysym.mod = input.modifiers;
#endif
	output->event.key.keysym.sym = SDL_GetKeyFromScancode (output->event.key.keysym.scancode);
	output->timestamp = input.timestamp;
	return true;
#else
	(void)output;
	return false;
#endif
}

void SDLInputThread::Kill () {
#if (defined(HX_WINDOWS) && !defined(HX_WINRT)) || (defined(HX_MACOS) && !defined(IPHONE) && !defined(APPLETV))
	SDL_AtomicSet (&running, 0);
	if (thread) SDL_WaitThread (thread, NULL);
	thread = NULL;
	if (mutex) {
		SDL_LockMutex (mutex);
		pending.clear (); windows.clear ();
		SDL_UnlockMutex (mutex);
		SDL_DestroyMutex (mutex);
	}
	if (ready) SDL_DestroySemaphore (ready);
	mutex = NULL; ready = NULL;
#if defined(HX_MACOS) && !defined(IPHONE) && !defined(APPLETV)
	SDL_AtomicSet (&focusedWindow, 0);
#endif
#endif
}
void SDLInputThread::SetFocus (Uint32 windowID, bool focused) {
#if defined(HX_MACOS) && !defined(IPHONE) && !defined(APPLETV)
	if (focused) SDL_AtomicSet (&focusedWindow, (int)windowID);
	else SDL_AtomicCAS (&focusedWindow, (int)windowID, 0);
#else
	(void)windowID;
	(void)focused;
#endif
}
}
