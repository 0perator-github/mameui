// For licensing and usage information, read docs/winui_license.txt
// MASTER
// ============================================================================

// Written by Mike Haaland <mhaaland@hypertech.com>

#ifndef MAMEUI_WINAPP_SPLITTER_H
#define MAMEUI_WINAPP_SPLITTER_H

#pragma once

inline constexpr int SPLITTER_WIDTH = 4;
inline constexpr int MIN_VIEW_WIDTH = 10;

enum eSplitterHits
{
	SPLITTER_HITNOTHING = 0,
	SPLITTER_HITITEM
};

using HZSPLITTER = struct horizontal_splitter
{
	HWND m_hWnd;
	HWND m_hWndLeft;
	HWND m_hWndRight;
	RECT m_limitRect;
	RECT m_dragRect;
	void (*m_func)(HWND hWnd, LPRECT lpRect);
};
using LPHZSPLITTER = HZSPLITTER*;

// Splitter routines
void    OnMouseMove(HWND hWnd, UINT nFlags, POINTS p);
void    OnLButtonDown(HWND hWnd, UINT nFlags, POINTS p);
void    OnLButtonUp(HWND hWnd, UINT nFlags, POINTS p);
void    OnSizeSplitter(HWND hWnd);
void    AddSplitter(HWND hWnd, HWND hWndLeft, HWND hWndRight, void (*func)(HWND hWnd,LPRECT lpRect));
void    RecalcSplitters(void);
void    ConstrainSplitterOffsets(int clientWidth);
void    AdjustSplitter1Rect(HWND hWnd, LPRECT lpRect);
int     GetMinimumSplitterWindowWidth(void);
bool    InitSplitters(void);
void    SplittersExit(void);
int     GetSplitterCount(void);

extern int *nSplitterOffset;

using SPLITTERINFO = struct splitter_info
{
	double dPosition;
	int nSplitterWindow;
	int nLeftWindow;
	int nRightWindow;
	void (*pfnAdjust)(HWND hWnd, LPRECT lpRect);
};

#ifdef MESS
const SPLITTERINFO g_splitterInfo[] =
{
	{ 0.15,  IDC_SPLITTER,  IDC_TREE,  IDC_LIST,    AdjustSplitter1Rect },
	{ 0.5,  IDC_SPLITTER2, IDC_LIST,  IDC_SWTAB,   AdjustSplitter1Rect },
	{ 0.9, IDC_SPLITTER3, IDC_SWTAB, IDC_SSFRAME, nullptr },
	{ -1 }
};
#else
const SPLITTERINFO g_splitterInfo[] =
{
	{ 0.25, IDC_SPLITTER,  IDC_TREE,  IDC_LIST,    AdjustSplitter1Rect },
	{ 0.5,  IDC_SPLITTER2, IDC_LIST,  IDC_SSFRAME, nullptr },
	{ -1 }
};
#endif

//extern const SPLITTERINFO g_splitterInfo[];

#endif // MAMEUI_WINAPP_SPLITTER_H
