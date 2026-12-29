#ifndef LIME_SDL_INPUT_THREAD
#define LIME_SDL_INPUT_THREAD

#include <SDL.h>
#include <stdint.h>

namespace lime {

	// Structure since SDL_Event in SDL2 pass timestamp in int32 and not int64 (Remove this when repo moves to SDL3)
	struct ThreadedKeyInput {
		SDL_Event event;
		int64_t timestamp;
	};

	class SDLInputThread {

		public:

			static bool Init (Uint64 startCounter);
			static bool pushInputs (ThreadedKeyInput* input);
			static void RegisterWindow (void* nativeWindow, Uint32 windowID);
			static void UnregisterWindow (void* nativeWindow);
			static void SetFocus (Uint32 windowID, bool focused);
			static void Kill ();
			static Uint32 delayMs;

        private:
			static int updateInputThread (void* unused);

	};


}


#endif
