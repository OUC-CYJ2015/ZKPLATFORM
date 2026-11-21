#pragma once

namespace ZKApp
{
	/**编码调整*/
	#pragma execution_character_set("utf-8")

	/**常用宏*/
	#define EPSILON		1e-3
	#define EPSILONX	1e-6
	#define PAI			3.14159265358979

	/**对象指针*/
	typedef void*				intptr;
	typedef int					zk_int;
	typedef double				zk_double;
	typedef bool				zk_bool;
	typedef float				zk_float;
	typedef char				zk_char;
	typedef unsigned char		zk_uchar;
	typedef unsigned long		zk_ulong;
	typedef void*				zk_intptr;
	typedef size_t				zk_size;
	typedef wchar_t				zk_wchar;
	typedef unsigned long long  ObjectId;

	typedef void(*Comtion)		();
	typedef void(*ComtionV)		(...);
	typedef void(*ComtionX)		(QVariant*);
	typedef void(*ComtionY)		(QVariantMap inVarMap, QVariantMap& outVarMap);

	/**内存管理*/
	#ifndef PTR_DELETE
	#define PTR_DELETE(p) { if(p) { delete (p); (p) = nullptr; } }
	#endif

	/**渲染内容*/
	enum DatumType
	{
		AXIS_NO,	//空
		AXIS_X,		//x轴
		AXIS_Y,		//y轴
		AXIS_Z,		//z轴
		AXIS_XOY,	//xy二维平面
		AXIS_YOZ,	//yz二维平面
		AXIS_ZOX	//xz二维平面
	};

	/**渲染内容*/
	enum RerenderMode
	{
		RM_Default	= 0,	// 重渲全部
		RM_Vertices = 1,	// 重渲顶点数据
		RM_Matrix	= 2,	// 重渲偏移矩阵
		RM_Material = 3,    // 重渲材质替换
		RM_Status	= 4,    // 重渲状态
		RM_COLOR    = 5,	// 重渲颜色
		RM_SHADER   = 6		// 重置着色器
	};

	/**鼠标样式*/
	enum MouseMode
	{
		Default	  = 0,	// 默认模式
		Select    = 1,	// 选择模式
		SelectAsm = 2,	// 选择模式
		Locate    = 3,	// 定位模式
		Drag      = 4	// 拖动模式
	};

	/**模型掩码*/
	enum ModelMask
	{
		MS_VISIBLE       = 0xFFFFFFFF,
		MS_UNVISIBLE     = 0x00000000,
		MS_HITMASK       = 0xFFFFFF00,
		MS_NOTHITNOTCAST = 0x0000000F,
		MS_NOTHIT		 = 0x000000F0,
		MS_NOTCASTSHADOW = 0x00000F00
	};

	/**GROUP或者GEOM对象的warm状态*/
	enum WarmState
	{
		WS_NORMAL = 0,
		WS_MOVE = 1,
		WS_SELECT = 2
	};

	/**OPENGL枚举值, 见GL.h*/
	#define GL_LIGHTING                       0x0B50
	#define GL_DEPTH_TEST                     0x0B71
	#define GL_BLEND_DST                      0x0BE0
	#define GL_BLEND_SRC                      0x0BE1
	#define GL_BLEND                          0x0BE2
	#define GL_CULL_FACE                      0x0B44
	#define GL_CULL_FACE_MODE                 0x0B45
	#define GL_FRONT_FACE                     0x0B46

	/* LightName */
	#define GL_LIGHT0                         0x4000
	#define GL_LIGHT1                         0x4001
	#define GL_LIGHT2                         0x4002
	#define GL_LIGHT3                         0x4003
	#define GL_LIGHT4                         0x4004
	#define GL_LIGHT5                         0x4005
	#define GL_LIGHT6                         0x4006
	#define GL_LIGHT7                         0x4007

	/* LightParameter */
	#define GL_AMBIENT                        0x1200
	#define GL_DIFFUSE                        0x1201
	#define GL_SPECULAR                       0x1202
	#define GL_POSITION                       0x1203
	#define GL_SPOT_DIRECTION                 0x1204
	#define GL_SPOT_EXPONENT                  0x1205
	#define GL_SPOT_CUTOFF                    0x1206
	#define GL_CONSTANT_ATTENUATION           0x1207
	#define GL_LINEAR_ATTENUATION             0x1208
	#define GL_QUADRATIC_ATTENUATION          0x1209


	#define GL_POINT    0x1B00
	#define GL_LINE     0x1B01
	#define GL_FILL     0x1B02

	enum PolygonMode
	{
		zPOINT = GL_POINT,
		zLINE = GL_LINE,
		zFILL = GL_FILL
	};

	/**模板测试函数*/
	enum StencilFun
	{
		NEVER = 0x0200,
		LESS = 0x0201,
		EQUAL = 0x0202,
		LEQUAL = 0x0203,
		GREATER = 0x0204,
		NOTEQUAL = 0x0205,
		GEQUAL = 0x0206,
		ALWAYS = 0x0207
	};

	/**模板测试规则*/
	enum StencilOp
	{
		KEEP = 0x1E00,
		ZERO = 0,
		REPLACE = 0x1E01,
		INCR = 0x1E02,
		DECR = 0x1E03,
		//INVERT = GL_INVERT,
		//INCR_WRAP = GL_INCR_WRAP,
		//DECR_WRAP = GL_DECR_WRAP
	};

	/**绘制模式*/
	enum DrawArrays_Mode
	{
		zPOINTS = 0x0000,
		LINES = 0x0001,
		LINE_LOOP = 0x0002,
		LINE_STRIP = 0x0003,
		TRIANGLES = 0x0004,
		TRIANGLE_STRIP = 0x0005,
		TRIANGLE_FAN = 0x0006,
		QUADS = 0x0007,
		QUAD_STRIP = 0x0008,
		POLYGON = 0x0009
	};

	/**属性状态*/
	enum StateAttribute_Values
	{
		/** means that associated GLMode and Override is disabled.*/
		OFF = 0x0,
		/** means that associated GLMode is enabled and Override is disabled.*/
		ON = 0x1,
		/** Overriding of GLMode's or StateAttributes is enabled, so that state below it is overridden.*/
		OVERRIDE = 0x2,
		/** Protecting of GLMode's or StateAttributes is enabled, so that state from above cannot override this and below state.*/
		PROTECTED = 0x4,
		/** means that GLMode or StateAttribute should be inherited from above.*/
		INHERIT = 0x8
	};

	/**渲染微调*/
	enum RenderingHint
	{
		DEFAULT_BIN = 0,
		OPAQUE_BIN = 1,
		TRANSPARENT_BIN = 2
	};

	/**文本对齐方式*/
	enum TextAlignType
	{
		LEFT_TOP,
		LEFT_CENTER,
		LEFT_BOTTOM,

		CENTER_TOP,
		CENTER_CENTER,
		CENTER_BOTTOM,

		RIGHT_TOP,
		RIGHT_CENTER,
		RIGHT_BOTTOM,

		LEFT_BASE_LINE,
		CENTER_BASE_LINE,
		RIGHT_BASE_LINE,

		LEFT_BOTTOM_BASE_LINE,
		CENTER_BOTTOM_BASE_LINE,
		RIGHT_BOTTOM_BASE_LINE,

		BASE_LINE = LEFT_BASE_LINE /// default.
	};

	/**文字描边类型类型*/
	enum TextBackdropType
	{
		DROP_SHADOW_BOTTOM_RIGHT = 0,  // usually the type of shadow you see
		DROP_SHADOW_CENTER_RIGHT,
		DROP_SHADOW_TOP_RIGHT,
		DROP_SHADOW_BOTTOM_CENTER,
		DROP_SHADOW_TOP_CENTER,
		DROP_SHADOW_BOTTOM_LEFT,
		DROP_SHADOW_CENTER_LEFT,
		DROP_SHADOW_TOP_LEFT,
		DROP_OUTLINE,
		DROP_NONE
	};

	/**文字轴朝向类型*/
	enum TextAxisAlignType
	{
		XY_PLANE,
		REVERSED_XY_PLANE,
		XZ_PLANE,
		REVERSED_XZ_PLANE,
		YZ_PLANE,
		REVERSED_YZ_PLANE,
		SCREEN,
		USER_DEFINED_ROTATION
	};

	/**鼠标掩码*/
	enum MouseButtonMask {
		NO_MOUSE_BUTTON = 0,
		LEFT_MOUSE_BUTTON = 1 << 0,
		MIDDLE_MOUSE_BUTTON = 1 << 1,
		RIGHT_MOUSE_BUTTON = 1 << 2
	};

	/**事件类型*/
	enum EventType {
		NONE = 0,
		PUSH = 1 << 0,
		RELEASE = 1 << 1,
		DOUBLECLICK = 1 << 2,
		DRAG = 1 << 3,
		MOVE = 1 << 4,
		KEYDOWN = 1 << 5,
		KEYUP = 1 << 6,
		FRAME = 1 << 7,
		RESIZE = 1 << 8,
		SCROLL = 1 << 9,
		PEN_PRESSURE = 1 << 10,
		PEN_ORIENTATION = 1 << 11,
		PEN_PROXIMITY_ENTER = 1 << 12,
		PEN_PROXIMITY_LEAVE = 1 << 13,
		CLOSE_WINDOW = 1 << 14,
		QUIT_APPLICATION = 1 << 15,
		USER = 1 << 16
	};

	/**组合键*/
	enum ModKeyMask
	{
		MODKEY_LEFT_SHIFT = 0x0001,
		MODKEY_RIGHT_SHIFT = 0x0002,
		MODKEY_LEFT_CTRL = 0x0004,
		MODKEY_RIGHT_CTRL = 0x0008,
		MODKEY_LEFT_ALT = 0x0010,
		MODKEY_RIGHT_ALT = 0x0020,
		MODKEY_LEFT_META = 0x0040,
		MODKEY_RIGHT_META = 0x0080,
		MODKEY_LEFT_SUPER = 0x0100,
		MODKEY_RIGHT_SUPER = 0x0200,
		MODKEY_LEFT_HYPER = 0x0400,
		MODKEY_RIGHT_HYPER = 0x0800,
		MODKEY_NUM_LOCK = 0x1000,
		MODKEY_CAPS_LOCK = 0x2000,
		MODKEY_CTRL = (MODKEY_LEFT_CTRL | MODKEY_RIGHT_CTRL),
		MODKEY_SHIFT = (MODKEY_LEFT_SHIFT | MODKEY_RIGHT_SHIFT),
		MODKEY_ALT = (MODKEY_LEFT_ALT | MODKEY_RIGHT_ALT),
		MODKEY_META = (MODKEY_LEFT_META | MODKEY_RIGHT_META),
		MODKEY_SUPER = (MODKEY_LEFT_SUPER | MODKEY_RIGHT_SUPER),
		MODKEY_HYPER = (MODKEY_LEFT_HYPER | MODKEY_RIGHT_HYPER)
	};

	/**键盘码*/
	enum KeyCode
	{
		KEY_Space = 0x20,

		KEY_0 = '0',
		KEY_1 = '1',
		KEY_2 = '2',
		KEY_3 = '3',
		KEY_4 = '4',
		KEY_5 = '5',
		KEY_6 = '6',
		KEY_7 = '7',
		KEY_8 = '8',
		KEY_9 = '9',
		KEY_A = 'a',
		KEY_B = 'b',
		KEY_C = 'c',
		KEY_D = 'd',
		KEY_E = 'e',
		KEY_F = 'f',
		KEY_G = 'g',
		KEY_H = 'h',
		KEY_I = 'i',
		KEY_J = 'j',
		KEY_K = 'k',
		KEY_L = 'l',
		KEY_M = 'm',
		KEY_N = 'n',
		KEY_O = 'o',
		KEY_P = 'p',
		KEY_Q = 'q',
		KEY_R = 'r',
		KEY_S = 's',
		KEY_T = 't',
		KEY_U = 'u',
		KEY_V = 'v',
		KEY_W = 'w',
		KEY_X = 'x',
		KEY_Y = 'y',
		KEY_Z = 'z',

		KEY_Exclaim = 0x21,
		KEY_Quotedbl = 0x22,
		KEY_Hash = 0x23,
		KEY_Dollar = 0x24,
		KEY_Ampersand = 0x26,
		KEY_Quote = 0x27,
		KEY_Leftparen = 0x28,
		KEY_Rightparen = 0x29,
		KEY_Asterisk = 0x2A,
		KEY_Plus = 0x2B,
		KEY_Comma = 0x2C,
		KEY_Minus = 0x2D,
		KEY_Period = 0x2E,
		KEY_Slash = 0x2F,
		KEY_Colon = 0x3A,
		KEY_Semicolon = 0x3B,
		KEY_Less = 0x3C,
		KEY_Equals = 0x3D,
		KEY_Greater = 0x3E,
		KEY_Question = 0x3F,
		KEY_At = 0x40,
		KEY_Leftbracket = 0x5B,
		KEY_Backslash = 0x5C,
		KEY_Rightbracket = 0x5D,
		KEY_Caret = 0x5E,
		KEY_Underscore = 0x5F,
		KEY_Backquote = 0x60,

		KEY_BackSpace = 0xFF08,        /* back space, back char */
		KEY_Tab = 0xFF09,
		KEY_Linefeed = 0xFF0A,        /* Linefeed, LF */
		KEY_Clear = 0xFF0B,
		KEY_Return = 0xFF0D,        /* Return, enter */
		KEY_Pause = 0xFF13,        /* Pause, hold */
		KEY_Scroll_Lock = 0xFF14,
		KEY_Sys_Req = 0xFF15,
		KEY_Escape = 0xFF1B,
		KEY_Delete = 0xFFFF,        /* Delete, rubout */


		/* Cursor control & motion */

		KEY_Home = 0xFF50,
		KEY_Left = 0xFF51,        /* Move left, left arrow */
		KEY_Up = 0xFF52,        /* Move up, up arrow */
		KEY_Right = 0xFF53,        /* Move right, right arrow */
		KEY_Down = 0xFF54,        /* Move down, down arrow */
		KEY_Prior = 0xFF55,        /* Prior, previous */
		KEY_Page_Up = 0xFF55,
		KEY_Next = 0xFF56,        /* Next */
		KEY_Page_Down = 0xFF56,
		KEY_End = 0xFF57,        /* EOL */
		KEY_Begin = 0xFF58,        /* BOL */


		/* Misc Functions */

		KEY_Select = 0xFF60,        /* Select, mark */
		KEY_Print = 0xFF61,
		KEY_Execute = 0xFF62,        /* Execute, run, do */
		KEY_Insert = 0xFF63,        /* Insert, insert here */
		KEY_Undo = 0xFF65,        /* Undo, oops */
		KEY_Redo = 0xFF66,        /* redo, again */
		KEY_Menu = 0xFF67,        /* On Windows, this is VK_APPS, the context-menu key */
		KEY_Find = 0xFF68,        /* Find, search */
		KEY_Cancel = 0xFF69,        /* Cancel, stop, abort, exit */
		KEY_Help = 0xFF6A,        /* Help */
		KEY_Break = 0xFF6B,
		KEY_Mode_switch = 0xFF7E,        /* Character set switch */
		KEY_Script_switch = 0xFF7E,        /* Alias for mode_switch */
		KEY_Num_Lock = 0xFF7F,

		/* Keypad Functions, keypad numbers cleverly chosen to map to ascii */

		KEY_KP_Space = 0xFF80,        /* space */
		KEY_KP_Tab = 0xFF89,
		KEY_KP_Enter = 0xFF8D,        /* enter */
		KEY_KP_F1 = 0xFF91,        /* PF1, KP_A, ... */
		KEY_KP_F2 = 0xFF92,
		KEY_KP_F3 = 0xFF93,
		KEY_KP_F4 = 0xFF94,
		KEY_KP_Home = 0xFF95,
		KEY_KP_Left = 0xFF96,
		KEY_KP_Up = 0xFF97,
		KEY_KP_Right = 0xFF98,
		KEY_KP_Down = 0xFF99,
		KEY_KP_Prior = 0xFF9A,
		KEY_KP_Page_Up = 0xFF9A,
		KEY_KP_Next = 0xFF9B,
		KEY_KP_Page_Down = 0xFF9B,
		KEY_KP_End = 0xFF9C,
		KEY_KP_Begin = 0xFF9D,
		KEY_KP_Insert = 0xFF9E,
		KEY_KP_Delete = 0xFF9F,
		KEY_KP_Equal = 0xFFBD,        /* equals */
		KEY_KP_Multiply = 0xFFAA,
		KEY_KP_Add = 0xFFAB,
		KEY_KP_Separator = 0xFFAC,       /* separator, often comma */
		KEY_KP_Subtract = 0xFFAD,
		KEY_KP_Decimal = 0xFFAE,
		KEY_KP_Divide = 0xFFAF,

		KEY_KP_0 = 0xFFB0,
		KEY_KP_1 = 0xFFB1,
		KEY_KP_2 = 0xFFB2,
		KEY_KP_3 = 0xFFB3,
		KEY_KP_4 = 0xFFB4,
		KEY_KP_5 = 0xFFB5,
		KEY_KP_6 = 0xFFB6,
		KEY_KP_7 = 0xFFB7,
		KEY_KP_8 = 0xFFB8,
		KEY_KP_9 = 0xFFB9,

		/*
		 * Auxiliary Functions; note the duplicate definitions for left and right
		 * function keys;  Sun keyboards and a few other manufactures have such
		 * function key groups on the left and/or right sides of the keyboard.
		 * We've not found a keyboard with more than 35 function keys total.
		 */

		KEY_F1 = 0xFFBE,
		KEY_F2 = 0xFFBF,
		KEY_F3 = 0xFFC0,
		KEY_F4 = 0xFFC1,
		KEY_F5 = 0xFFC2,
		KEY_F6 = 0xFFC3,
		KEY_F7 = 0xFFC4,
		KEY_F8 = 0xFFC5,
		KEY_F9 = 0xFFC6,
		KEY_F10 = 0xFFC7,
		KEY_F11 = 0xFFC8,
		KEY_F12 = 0xFFC9,
		KEY_F13 = 0xFFCA,
		KEY_F14 = 0xFFCB,
		KEY_F15 = 0xFFCC,
		KEY_F16 = 0xFFCD,
		KEY_F17 = 0xFFCE,
		KEY_F18 = 0xFFCF,
		KEY_F19 = 0xFFD0,
		KEY_F20 = 0xFFD1,
		KEY_F21 = 0xFFD2,
		KEY_F22 = 0xFFD3,
		KEY_F23 = 0xFFD4,
		KEY_F24 = 0xFFD5,
		KEY_F25 = 0xFFD6,
		KEY_F26 = 0xFFD7,
		KEY_F27 = 0xFFD8,
		KEY_F28 = 0xFFD9,
		KEY_F29 = 0xFFDA,
		KEY_F30 = 0xFFDB,
		KEY_F31 = 0xFFDC,
		KEY_F32 = 0xFFDD,
		KEY_F33 = 0xFFDE,
		KEY_F34 = 0xFFDF,
		KEY_F35 = 0xFFE0,

		/* Modifiers */

		KEY_Shift_L = 0xFFE1,        /* Left shift */
		KEY_Shift_R = 0xFFE2,        /* Right shift */
		KEY_Control_L = 0xFFE3,        /* Left control */
		KEY_Control_R = 0xFFE4,        /* Right control */
		KEY_Caps_Lock = 0xFFE5,        /* Caps lock */
		KEY_Shift_Lock = 0xFFE6,        /* Shift lock */

		KEY_Meta_L = 0xFFE7,        /* Left meta */
		KEY_Meta_R = 0xFFE8,        /* Right meta */
		KEY_Alt_L = 0xFFE9,        /* Left alt */
		KEY_Alt_R = 0xFFEA,        /* Right alt */
		KEY_Super_L = 0xFFEB,        /* Left super */
		KEY_Super_R = 0xFFEC,        /* Right super */
		KEY_Hyper_L = 0xFFED,        /* Left hyper */
		KEY_Hyper_R = 0xFFEE         /* Right hyper */
	};


	/**事件数据*/
	struct EventSignalData
	{
		EventSignalData(){
			x = y = -1;
			w = h = 0;
		}
		MouseButtonMask mouseBtnMask;   //左右中键
		EventType eventType;			//事件类型,push,release,doubleclick,drag...
		ModKeyMask modMask;				//其他控制键,ctrl,shift,alt,space...
		KeyCode  keycode;				//键盘key码,
		QVariant value;					//预留参数
		int x, y;						//光标位置
		int w, h;						//窗口大小
	};
}