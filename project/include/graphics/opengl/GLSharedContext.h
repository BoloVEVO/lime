#ifndef LIME_GRAPHICS_OPENGL_GL_SHARED_CONTEXT_H
#define LIME_GRAPHICS_OPENGL_GL_SHARED_CONTEXT_H

namespace lime {

	class GLSharedContext {

		public:

			virtual ~GLSharedContext () {}
			virtual bool MakeCurrent () = 0;
			virtual bool ReleaseCurrent () = 0;
			// The drawable must be destroyed on the thread that created it.
			virtual bool Close () = 0;

	};

}

#endif
