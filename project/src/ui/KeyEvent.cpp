#include <system/CFFI.h>
#include <ui/KeyEvent.h>


namespace lime {


	ValuePointer* KeyEvent::callback = 0;
	ValuePointer* KeyEvent::eventObject = 0;

	static double id_keyCode;
	static int id_modifier;
	static int id_timestamp;
	static int id_type;
	static int id_windowID;
	static int id_useThread;
	static int id_timestampHigh;
	static int id_timestampLow;
	static bool init = false;


	KeyEvent::KeyEvent () {

		keyCode = 0;
		modifier = 0;
		timestamp = 0;
		type = KEY_DOWN;
		windowID = 0;
		useThread = false;
		timestampHigh = 0;
		timestampLow = 0;

	}


	void KeyEvent::Dispatch (KeyEvent* event) {

		if (KeyEvent::callback) {

			if (KeyEvent::eventObject->IsCFFIValue ()) {

				if (!init) {

					id_keyCode = val_id ("keyCode");
					id_modifier = val_id ("modifier");
					id_timestamp = val_id ("timestamp");
					id_type = val_id ("type");
					id_windowID = val_id ("windowID");
					id_useThread = val_id ("useThread");
					id_timestampHigh = val_id ("timestampHigh");
					id_timestampLow = val_id ("timestampLow");
					init = true;

				}

				value object = (value)KeyEvent::eventObject->Get ();

				alloc_field (object, id_keyCode, alloc_float (event->keyCode));
				alloc_field (object, id_modifier, alloc_int (event->modifier));
				alloc_field (object, id_timestamp, alloc_int (event->timestamp));
				alloc_field (object, id_type, alloc_int (event->type));
				alloc_field (object, id_windowID, alloc_int (event->windowID));
				alloc_field (object, id_useThread, alloc_bool (event->useThread));
				alloc_field (object, id_timestampHigh, alloc_int (event->timestampHigh));
				alloc_field (object, id_timestampLow, alloc_int (event->timestampLow));

			} else {

				KeyEvent* eventObject = (KeyEvent*)KeyEvent::eventObject->Get ();

				eventObject->keyCode = event->keyCode;
				eventObject->modifier = event->modifier;
				eventObject->timestamp = event->timestamp;
				eventObject->type = event->type;
				eventObject->windowID = event->windowID;
				eventObject->useThread = event->useThread;
				eventObject->timestampHigh = event->timestampHigh;
				eventObject->timestampLow = event->timestampLow;

			}

			KeyEvent::callback->Call ();

		}

	}


}
