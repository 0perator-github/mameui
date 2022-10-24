// For licensing and usage information, read docs/winui_license.txt
// MASTER
// ============================================================================

// ============================================================================
// splitters.cpp - Splitter bar support
// ============================================================================

// standard C++ headers
#include <algorithm>
#include <filesystem>

// standard windows headers
#include "winapi_common.h"

// MAME headers
#include "emu.h"

// MAMEUI headers
#include "dialog_boxes.h"
#include "windows_controls.h"
#include "windows_gdi.h"
#include "menus_other_res.h"
#include "system_services.h"
#include "windows_input.h"
#include "windows_messages.h"

#include "bitmask.h"
#include "mui_opts.h"
#include "resource.h"
#include "screenshot.h"
#include "winui.h"

#include "splitters.h"

using namespace mameui::winapi;

// Local Variables
static bool         bTracking = 0;
static int          numSplitters = 0;
static int          currentSplitter = 0;
static HZSPLITTER   *splitter;
static LPHZSPLITTER lpCurSpltr = 0;
static HCURSOR      hSplitterCursor = 0;

int *nSplitterOffset;

bool InitSplitters(void)
{
	// load the cursor for the splitter
	hSplitterCursor = menus::load_cursor(system_services::get_module_handle(0), menus::make_int_resource(IDC_CURSOR_HSPLIT));

	int nSplitterCount = GetSplitterCount();

	splitter = new HZSPLITTER[nSplitterCount];
	if (!splitter)
		goto error;

	nSplitterOffset = new int[nSplitterCount];
	if (!nSplitterOffset)
		goto error;

	return true;

error:
	SplittersExit();
	return false;
}

void SplittersExit(void)
{
	if (splitter)
		delete[] splitter;

	if (nSplitterOffset)
		delete[] nSplitterOffset;
}


static int GetMinimumPaneWidth(HWND pane)
{
	const int controlId = dialog_boxes::get_dlg_ctrl_id(pane);
	int minimumWidth = 20;

	if (controlId == IDC_TREE)
	{
		for (HTREEITEM item = controls::tree_view::get_root(pane); item; item = controls::tree_view::get_next_sibling(pane, item))
		{
			RECT textRect{};
			if (controls::tree_view::get_item_rect(pane, item, &textRect, TRUE))
				minimumWidth = std::max(minimumWidth, static_cast<int>(textRect.right) + 8);
		}
	}
	else if (controlId == IDC_LIST)
	{
		HWND gamePickerList = dialog_boxes::get_dlg_item(windows::get_parent(pane), IDC_LIST);
		if (gamePickerList)
			minimumWidth = std::max(minimumWidth, controls::list_view::get_column_width(gamePickerList, 0) + 8);
	}
	else if (controlId == IDC_SWTAB)
	{
		HWND softwareFilesList = dialog_boxes::get_dlg_item(windows::get_parent(pane), IDC_SWLIST);
		if (softwareFilesList)
			minimumWidth = std::max(minimumWidth, controls::list_view::get_column_width(softwareFilesList, 0) + 8);
	}
	else if (controlId == IDC_SSFRAME)
	{
		minimumWidth = std::max(minimumWidth, GetMinimumScreenShotWindowWidth());
	}

	return minimumWidth;
}

void ConstrainSplitterOffsets(int clientWidth)
{
	const int splitterCount = GetSplitterCount();
	HWND mainWindow = GetMainWindow();
	if (!nSplitterOffset || !mainWindow || splitterCount <= 0)
		return;

	int minimumClientWidth = SPLITTER_WIDTH;
	for (int i = 0; i < splitterCount; ++i)
	{
		HWND pane = dialog_boxes::get_dlg_item(mainWindow, g_splitterInfo[i].nLeftWindow);
		if (!pane)
			return;
		minimumClientWidth += GetMinimumPaneWidth(pane) + SPLITTER_WIDTH;
	}

	HWND lastPane = dialog_boxes::get_dlg_item(mainWindow, g_splitterInfo[splitterCount - 1].nRightWindow);
	if (!lastPane)
		return;
	minimumClientWidth += GetMinimumPaneWidth(lastPane);
	if (clientWidth < minimumClientWidth)
		return;

	for (int i = splitterCount - 1; i >= 0; --i)
	{
		int minimumLeftWidth = SPLITTER_WIDTH;
		for (int j = 0; j <= i; ++j)
		{
			HWND pane = dialog_boxes::get_dlg_item(mainWindow, g_splitterInfo[j].nLeftWindow);
			if (!pane)
				return;
			minimumLeftWidth += GetMinimumPaneWidth(pane);
			if (j < i)
				minimumLeftWidth += SPLITTER_WIDTH;
		}

		int minimumRightWidth = 0;
		for (int j = i; j < splitterCount; ++j)
		{
			HWND pane = dialog_boxes::get_dlg_item(mainWindow, g_splitterInfo[j].nRightWindow);
			if (!pane)
				return;
			minimumRightWidth += GetMinimumPaneWidth(pane);
			if (j < splitterCount - 1)
				minimumRightWidth += SPLITTER_WIDTH;
		}

		int maximumPosition = clientWidth - SPLITTER_WIDTH - minimumRightWidth;
		if (i < splitterCount - 1)
		{
			HWND pane = dialog_boxes::get_dlg_item(mainWindow, g_splitterInfo[i].nRightWindow);
			if (!pane)
				return;
			maximumPosition = std::min(maximumPosition,
				nSplitterOffset[i + 1] - SPLITTER_WIDTH - GetMinimumPaneWidth(pane));
		}

		if (maximumPosition < minimumLeftWidth)
			return;

		nSplitterOffset[i] = std::clamp(nSplitterOffset[i], minimumLeftWidth, maximumPosition);
	}
}

int GetMinimumSplitterWindowWidth(void)
{
	HWND mainWindow = GetMainWindow();
	const int splitterCount = GetSplitterCount();
	if (!mainWindow || !splitterCount)
		return 0;

	int minimumClientWidth = SPLITTER_WIDTH;
	for (int i = 0; i < splitterCount; ++i)
	{
		HWND pane = dialog_boxes::get_dlg_item(mainWindow, g_splitterInfo[i].nLeftWindow);
		if (!pane)
			return 0;
		minimumClientWidth += GetMinimumPaneWidth(pane) + SPLITTER_WIDTH;
	}

	HWND lastPane = dialog_boxes::get_dlg_item(mainWindow, g_splitterInfo[splitterCount - 1].nRightWindow);
	if (!lastPane)
		return 0;
	minimumClientWidth += GetMinimumPaneWidth(lastPane);

	RECT windowRect{ 0, 0, minimumClientWidth, 1 };
	const DWORD style = static_cast<DWORD>(windows::get_window_long_ptr(mainWindow, GWL_STYLE));
	const DWORD extendedStyle = static_cast<DWORD>(windows::get_window_long_ptr(mainWindow, GWL_EXSTYLE));
	if (!windows::adjust_window_rect_ex(&windowRect, style, menus::get_menu(mainWindow) != nullptr, extendedStyle))
		return 0;

	return static_cast<int>(windowRect.right - windowRect.left);
}

// Called with hWnd = Parent Window
static void CalcSplitter(HWND hWnd, LPHZSPLITTER lpSplitter)
{
	POINT p = {0,0};
	(void)gdi::client_to_screen(hWnd, &p);

	(void)windows::get_window_rect(lpSplitter->m_hWnd, &lpSplitter->m_dragRect);
	RECT leftRect, rightRect;
	(void)windows::get_window_rect(lpSplitter->m_hWndLeft, &leftRect);
	(void)windows::get_window_rect(lpSplitter->m_hWndRight, &rightRect);

	(void)gdi::offset_rect(&lpSplitter->m_dragRect, -p.x, -p.y);
	(void)gdi::offset_rect(&leftRect, -p.x, -p.y);
	(void)gdi::offset_rect(&rightRect, -p.x, -p.y);

	int dragWidth = lpSplitter->m_dragRect.right - lpSplitter->m_dragRect.left;

	lpSplitter->m_limitRect.left = leftRect.left + 20;
	lpSplitter->m_limitRect.right = rightRect.right - 20;
	lpSplitter->m_limitRect.top = lpSplitter->m_dragRect.top;
	lpSplitter->m_limitRect.bottom = lpSplitter->m_dragRect.bottom;
	if (lpSplitter->m_func)
		lpSplitter->m_func(hWnd, &lpSplitter->m_limitRect);

	lpSplitter->m_limitRect.left = std::max(lpSplitter->m_limitRect.left, leftRect.left + GetMinimumPaneWidth(lpSplitter->m_hWndLeft));
	lpSplitter->m_limitRect.right = std::min(lpSplitter->m_limitRect.right, rightRect.right - GetMinimumPaneWidth(lpSplitter->m_hWndRight));

	if (lpSplitter->m_dragRect.left < lpSplitter->m_limitRect.left)
		lpSplitter->m_dragRect.left = lpSplitter->m_limitRect.left;

	if (lpSplitter->m_dragRect.right > lpSplitter->m_limitRect.right)
		lpSplitter->m_dragRect.left = lpSplitter->m_limitRect.right - dragWidth;

	lpSplitter->m_dragRect.right = lpSplitter->m_dragRect.left + dragWidth;
}

void AdjustSplitter1Rect(HWND hWnd, LPRECT lpRect)
{
}

void RecalcSplitters(void)
{
	int i;

	for (i = 0; i < numSplitters; i++)
	{
		CalcSplitter(windows::get_parent(splitter[i].m_hWnd), &splitter[i]);
		nSplitterOffset[i] = splitter[i].m_dragRect.left;
	}

	for (i = numSplitters - 1; i >= 0; i--)
	{
		CalcSplitter(windows::get_parent(splitter[i].m_hWnd), &splitter[i]);
		nSplitterOffset[i] = splitter[i].m_dragRect.left;
	}

}

void OnSizeSplitter(HWND hWnd)
{
	static bool firstTime = true;
	bool changed = false;
	RECT rWindowRect;
	POINT p = {0,0};
	int i;
	int nSplitterCount = GetSplitterCount();

	if (firstTime)
	{
		for (i = 0; i < nSplitterCount; i++)
			nSplitterOffset[i] = GetSplitterPos(i);
		changed = true;
		firstTime = false;
	}

	(void)windows::get_window_rect(hWnd, &rWindowRect);

	for (i = 0; i < nSplitterCount; i++)
	{
		p.x = 0;
		p.y = 0;
		(void)gdi::client_to_screen(splitter[i].m_hWnd, &p);

		// We must change if our window is not in the window rect
		bool bMustChange = !gdi::pt_in_rect(&rWindowRect, p);

		// We should also change if we are ahead the next splitter
		if ((i < nSplitterCount-1) && (nSplitterOffset[i] >= nSplitterOffset[i+1]))
			bMustChange = true;

		// ...or if we are behind the previous splitter
		if ((i > 0) && (nSplitterOffset[i] <= nSplitterOffset[i-1]))
			bMustChange = true;
#ifdef MESS
		if ((i==1)&&(!is_flag_set(GetWindowPanes(), window_pane::SOFTWARE_PANE))) // software
			bMustChange = false;
		if ((i==2)&&(!is_flag_set(GetWindowPanes(), window_pane::SCREENSHOT_PANE))) // screenshot
			bMustChange = false;
#endif
		if (bMustChange)
		{
			nSplitterOffset[i] = (rWindowRect.right - rWindowRect.left) * g_splitterInfo[i].dPosition;
			changed = true;
		}
	}

	if (changed)
	{
		ResizePickerControls(hWnd);
		RecalcSplitters();
		//UpdateScreenShot();
	}
}

void AddSplitter(HWND hWnd, HWND hWndLeft, HWND hWndRight, void (*func)(HWND hWnd,LPRECT lpRect))
{
	LPHZSPLITTER lpSpltr = &splitter[numSplitters];

	if (numSplitters >= GetSplitterCount())
		return;

	lpSpltr->m_hWnd = hWnd;
	lpSpltr->m_hWndLeft = hWndLeft;
	lpSpltr->m_hWndRight = hWndRight;
	lpSpltr->m_func = func;
	CalcSplitter(windows::get_parent(hWnd), lpSpltr);

	numSplitters++;
}

static void OnInvertTracker(HWND hWnd, const RECT *rect)
{
	HDC hDC = gdi::get_dc(hWnd);
	HBRUSH hBrush = gdi::create_solid_brush(RGB(0xFF, 0xFF, 0xFF));
	HBRUSH hOldBrush = 0;

	if (hBrush != 0)
		hOldBrush = (HBRUSH)gdi::select_object(hDC, hBrush);
	(void)gdi::pat_blt(hDC, rect->left, rect->top, rect->right - rect->left, rect->bottom - rect->top, DSTINVERT);
	if (hOldBrush != 0)
		(void)gdi::select_object(hDC, hOldBrush);
	(void)gdi::release_dc(hWnd, hDC);
	(void)gdi::delete_brush(hBrush);
}

static void StartTracking(HWND hWnd, UINT hitArea)
{
	if (!bTracking && lpCurSpltr != 0 && hitArea == SPLITTER_HITITEM)
	{
		// Ensure we have an updated cursor structure
		CalcSplitter(hWnd, lpCurSpltr);
		// Draw the first splitter shadow
		OnInvertTracker(hWnd, &lpCurSpltr->m_dragRect);
		// Capture the mouse
		(void)input::set_capture(hWnd);
		// Set tracking to true
		bTracking = true;
		(void)menus::set_cursor(hSplitterCursor);
	}
}

static void StopTracking(HWND hWnd)
{
	if (bTracking)
	{
		// erase the tracking image
		OnInvertTracker(hWnd, &lpCurSpltr->m_dragRect);
		// Release the mouse
		(void)input::release_capture();
		// set tracking to false
		bTracking = false;
		(void)menus::set_cursor(menus::load_cursor(0, IDC_ARROW));
		// set the new splitter position
		nSplitterOffset[currentSplitter] = lpCurSpltr->m_dragRect.left;
		// Redraw the screen area
		ResizePickerControls(hWnd);
		UpdateScreenShot();
		(void)gdi::invalidate_rect(GetMainWindow(), nullptr, true);
	}
}

static UINT SplitterHitTest(HWND hWnd, POINTS p)
{
	POINT pt{};
	pt.x = p.x;
	pt.y = p.y;

	// Check which area we hit
	(void)gdi::client_to_screen(hWnd, &pt);

	RECT  rect;
	for (size_t i = 0; i < numSplitters; i++)
	{
		(void)windows::get_window_rect(splitter[i].m_hWnd, &rect);
		if (gdi::pt_in_rect(&rect, pt))
		{
			lpCurSpltr = &splitter[i];
			currentSplitter = i;
			// We hit the splitter
			return SPLITTER_HITITEM;
		}
	}
	lpCurSpltr = 0;
	// We missed the splitter
	return SPLITTER_HITNOTHING;
}

void OnMouseMove(HWND hWnd, UINT nFlags, POINTS p)
{
	if (bTracking) // move the tracking image
	{
		POINT pt{};
		pt.x = (int)p.x;
		pt.y = (int)p.y;

		(void)gdi::client_to_screen(hWnd, &pt);
		RECT rect;
		(void)windows::get_window_rect(hWnd, &rect);
		if (! gdi::pt_in_rect(&rect, pt))
		{
			if ((short)pt.x < (short)rect.left)
				pt.x = rect.left;
			if ((short)pt.x > (short)rect.right)
				pt.x = rect.right;
			pt.y = rect.top + 1;
		}

		(void)gdi::screen_to_client(hWnd, &pt);

		// Erase the old tracking image
		OnInvertTracker(hWnd, &lpCurSpltr->m_dragRect);

		// calc the new one based on p.x draw it
		int nWidth = lpCurSpltr->m_dragRect.right - lpCurSpltr->m_dragRect.left;
		lpCurSpltr->m_dragRect.right = pt.x + nWidth / 2;
		lpCurSpltr->m_dragRect.left  = pt.x - nWidth / 2;

		if (pt.x - nWidth / 2 > lpCurSpltr->m_limitRect.right)
		{
			lpCurSpltr->m_dragRect.right = lpCurSpltr->m_limitRect.right;
			lpCurSpltr->m_dragRect.left  = lpCurSpltr->m_dragRect.right - nWidth;
		}
		if (pt.x + nWidth / 2 < lpCurSpltr->m_limitRect.left)
		{
			lpCurSpltr->m_dragRect.left  = lpCurSpltr->m_limitRect.left;
			lpCurSpltr->m_dragRect.right = lpCurSpltr->m_dragRect.left + nWidth;
		}
		OnInvertTracker(hWnd, &lpCurSpltr->m_dragRect);
	}
	else
	{
		switch(SplitterHitTest(hWnd, p))
		{
		case SPLITTER_HITNOTHING:
			(void)menus::set_cursor(menus::load_cursor(0, IDC_ARROW));
			break;
		case SPLITTER_HITITEM:
			(void)menus::set_cursor(hSplitterCursor);
			break;
		}
	}
}

void OnLButtonDown(HWND hWnd, UINT nFlags, POINTS p)
{
	if (!bTracking) // See if we need to start a splitter drag
	{
		StartTracking(hWnd, SplitterHitTest(hWnd, p));
	}
}

void OnLButtonUp(HWND hWnd, UINT nFlags, POINTS p)
{
	if (bTracking)
	{
		StopTracking(hWnd);
	}
}

int GetSplitterCount(void)
{
	int nSplitterCount = 0;
	while(g_splitterInfo[nSplitterCount].dPosition > 0)
		nSplitterCount++;
	return nSplitterCount;
}

// End of file
