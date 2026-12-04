package lime.graphics.opengl;

import lime.ui.Window;
#if (lime_cffi && (cpp || neko || hl) && !cppia && !macro)
import lime._internal.backend.native.NativeCFFI;
import lime.system.CFFIPointer;
#end

/**
	An OpenGL context that shares texture and buffer objects with a window's
	context. It is intended for background uploads and has its own drawable.

	Create and dispose it on the window thread. The window's GL context must be
	current when creating it. At most one thread may make the shared context
	current; that thread must release it before another thread uses it or before
	it is disposed. The caller is responsible for synchronizing shared GL objects.

	Currently supported by the native SDL desktop backend. `create()` returns
	`null` when the backend cannot create a compatible shared context.
**/
@:access(lime._internal.backend.native.NativeCFFI)
@:access(lime.ui.Window)
class GLSharedContext
{
	#if (lime_cffi && (cpp || neko || hl) && !cppia && !macro)
	private var __handle:CFFIPointer;

	private function new(handle:CFFIPointer)
	{
		__handle = handle;
	}
	#else
	private function new() {}
	#end

	/**
		Creates a context sharing objects with `window`, or returns `null`.
		Call this on the window thread while that window's GL context is current.
	**/
	public static function create(window:Window):GLSharedContext
	{
		#if (lime_cffi && (cpp || neko || hl) && !cppia && !macro)
		if (window == null || window.context == null || window.__backend == null || window.__backend.handle == null) return null;
		var handle:CFFIPointer = NativeCFFI.lime_window_create_shared_gl_context(window.__backend.handle);
		return handle == null ? null : new GLSharedContext(handle);
		#else
		return null;
		#end
	}

	/** Makes this context current on the calling thread, if it is not in use elsewhere. **/
	public function makeCurrent():Bool
	{
		#if (lime_cffi && (cpp || neko || hl) && !cppia && !macro)
		return __handle != null && NativeCFFI.lime_shared_gl_context_make_current(__handle);
		#else
		return false;
		#end
	}

	/** Releases the context from the thread that made it current. **/
	public function releaseCurrent():Bool
	{
		#if (lime_cffi && (cpp || neko || hl) && !cppia && !macro)
		return __handle != null && NativeCFFI.lime_shared_gl_context_release_current(__handle);
		#else
		return false;
		#end
	}

	/**
		Destroys the context and its drawable on the creating thread. Returns false
		when called from another thread or while the context is current. Calling it
		again after success is harmless.
	**/
	public function dispose():Bool
	{
		#if (lime_cffi && (cpp || neko || hl) && !cppia && !macro)
		if (__handle == null) return true;
		if (!NativeCFFI.lime_shared_gl_context_close(__handle)) return false;
		__handle = null;
		return true;
		#else
		return true;
		#end
	}
}
