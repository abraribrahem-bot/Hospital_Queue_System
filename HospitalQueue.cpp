#pragma comment(linker, "/SUBSYSTEM:WINDOWS")
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "msimg32.lib")   // GradientFill (header bar)

#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <string>
using namespace std;

// ================= Data model =================
// Lower value = higher priority
enum PatientType { VIP = 0, ELDERLY = 1, NORMAL = 2, TYPE_COUNT };
static const char* TYPE_NAMES[TYPE_COUNT] = { "VIP", "Elderly", "Normal" };

struct Case {
	PatientType type;
	int arrivalTime;
	Case* next;
	Case(PatientType t, int tim) : type(t), arrivalTime(tim), next(NULL) {}
};

class Department {
	Case* head;
	int count;
	string name;

public:
	explicit Department(const string& n) : head(NULL), count(0), name(n) {}
	~Department() {
		while (head) { Case* t = head; head = head->next; delete t; }
	}
	Department(const Department&) = delete;
	Department& operator=(const Department&) = delete;

	int size() const { return count; }
	const string& getName() const { return name; }

	// Sorted insert: by type, then by arrival time (FIFO for ties)
	void add_patient(PatientType t, int tim) {
		Case* c = new Case(t, tim);
		Case** pp = &head;
		while (*pp && ((*pp)->type < t || ((*pp)->type == t && (*pp)->arrivalTime <= tim)))
			pp = &(*pp)->next;
		c->next = *pp;
		*pp = c;
		++count;
	}

	// Returns false if the queue is empty, otherwise fills msg
	bool call_patient(string& msg) {
		if (!head) return false;
		Case* t = head;
		head = head->next;
		--count;
		msg = "Now calling:  " + name + "  -  " + TYPE_NAMES[t->type] +
			"  (arrival " + to_string(t->arrivalTime) + ")";
		delete t;
		return true;
	}

	// Fills the ListView with the current queue; the type is kept in lParam for coloring
	void fill(HWND lv) const {
		SendMessageA(lv, WM_SETREDRAW, FALSE, 0);
		SendMessageA(lv, LVM_DELETEALLITEMS, 0, 0);
		int row = 0;
		for (Case* c = head; c; c = c->next, ++row) {
			char num[16], tim[16];
			snprintf(num, sizeof num, "%d", row + 1);
			snprintf(tim, sizeof tim, "%d", c->arrivalTime);

			LVITEMA it = {};
			it.mask = LVIF_TEXT | LVIF_PARAM;
			it.iItem = row;
			it.pszText = num;
			it.lParam = c->type;
			SendMessageA(lv, LVM_INSERTITEMA, 0, (LPARAM)&it);

			it.mask = LVIF_TEXT;
			it.iSubItem = 1;
			it.pszText = (char*)TYPE_NAMES[c->type];
			SendMessageA(lv, LVM_SETITEMTEXTA, row, (LPARAM)&it);

			it.iSubItem = 2;
			it.pszText = tim;
			SendMessageA(lv, LVM_SETITEMTEXTA, row, (LPARAM)&it);
		}
		SendMessageA(lv, WM_SETREDRAW, TRUE, 0);
		InvalidateRect(lv, NULL, TRUE);
	}
};

// ================= Theme (change colors here) =================
static const COLORREF CLR_PAGE_BG = RGB(243, 244, 246);  // window background (light gray)
static const COLORREF CLR_CARD_BG = RGB(255, 255, 255);  // white cards
static const COLORREF CLR_CARD_BORDER = RGB(226, 232, 240);  // card border
static const COLORREF CLR_HDR_LEFT = RGB(79, 70, 229);    // header gradient: indigo
static const COLORREF CLR_HDR_RIGHT = RGB(147, 51, 234);   //                  -> purple
static const COLORREF CLR_HDR_TEXT = RGB(255, 255, 255);
static const COLORREF CLR_HDR_SUB = RGB(224, 231, 255);
static const COLORREF CLR_LABEL = RGB(55, 65, 81);     // labels
static const COLORREF CLR_HINT = RGB(148, 163, 184);  // "(leave empty = auto)"
static const COLORREF CLR_STATUS = RGB(79, 70, 229);    // status line
static const COLORREF CLR_COUNT = RGB(5, 150, 105);    // "Waiting in ..."
static const COLORREF CLR_BTN_ADD = RGB(16, 185, 129);   // Add button (emerald)
static const COLORREF CLR_BTN_CALL = RGB(79, 70, 229);    // Call button (indigo)
static const COLORREF CLR_BTN_TEXT = RGB(255, 255, 255);

// Queue rows: text + soft background per patient type
static const COLORREF TYPE_COLORS[TYPE_COUNT] = { RGB(146, 64, 14),   RGB(30, 64, 175),   RGB(22, 101, 52) };
static const COLORREF TYPE_BG[TYPE_COUNT] = { RGB(254, 243, 199), RGB(219, 234, 254), RGB(220, 252, 231) };

// ================= Layout (client coordinates) =================
static const int CLIENT_W = 544, CLIENT_H = 612, HEADER_H = 64;
static const RECT CARD_FORM = { 16, 80, 528, 300 };
static const RECT CARD_LIST = { 16, 316, 528, 596 };

// ================= GUI state =================
// IDs start at 101 so they don't collide with IDOK/IDCANCEL (1/2) sent by IsDialogMessage
enum { ID_DEPT = 101, ID_TYPE, ID_TIME, ID_ADD, ID_CALL, ID_LIST };
static const int MAX_ARRIVAL = 999999;

Department emergency("Emergency");
Department opd("OPD");
HWND hDept, hType, hTime, hList, hStatus, hCount, hHint;
HFONT hFont = NULL, hBoldFont = NULL, hTitleFont = NULL;
HBRUSH hPageBrush = NULL, hCardBrush = NULL;
int nextArrival = 1;   // auto value used when the time field is left empty

Department& currentDept() {
	return SendMessageA(hDept, CB_GETCURSEL, 0, 0) == 0 ? emergency : opd;
}

void refresh() {
	Department& d = currentDept();
	d.fill(hList);
	string s = "Waiting in " + d.getName() + ": " + to_string(d.size());
	SetWindowTextA(hCount, s.c_str());
}

// ================= Drawing helpers =================
COLORREF darker(COLORREF c) {
	return RGB(GetRValue(c) * 3 / 4, GetGValue(c) * 3 / 4, GetBValue(c) * 3 / 4);
}

void roundRect(HDC dc, const RECT& r, COLORREF fill, COLORREF border, int radius) {
	HBRUSH br = CreateSolidBrush(fill);
	HPEN pen = CreatePen(PS_SOLID, 1, border);
	HGDIOBJ oldBr = SelectObject(dc, br), oldPen = SelectObject(dc, pen);
	RoundRect(dc, r.left, r.top, r.right, r.bottom, radius, radius);
	SelectObject(dc, oldBr); SelectObject(dc, oldPen);
	DeleteObject(br); DeleteObject(pen);
}

void drawText(HDC dc, const char* s, int x, int y, HFONT f, COLORREF c) {
	HGDIOBJ old = SelectObject(dc, f);
	SetBkMode(dc, TRANSPARENT);
	SetTextColor(dc, c);
	TextOutA(dc, x, y, s, lstrlenA(s));
	SelectObject(dc, old);
}

// Header gradient + white cards + section title
void paintWindow(HWND hwnd) {
	PAINTSTRUCT ps;
	HDC dc = BeginPaint(hwnd, &ps);

	TRIVERTEX v[2] = {
		{ 0, 0, (COLOR16)(GetRValue(CLR_HDR_LEFT) << 8), (COLOR16)(GetGValue(CLR_HDR_LEFT) << 8), (COLOR16)(GetBValue(CLR_HDR_LEFT) << 8), 0 },
		{ CLIENT_W, HEADER_H, (COLOR16)(GetRValue(CLR_HDR_RIGHT) << 8), (COLOR16)(GetGValue(CLR_HDR_RIGHT) << 8), (COLOR16)(GetBValue(CLR_HDR_RIGHT) << 8), 0 }
	};
	GRADIENT_RECT gr = { 0, 1 };
	GradientFill(dc, v, 2, &gr, 1, GRADIENT_FILL_RECT_H);

	drawText(dc, "Hospital Queue System", 24, 10, hTitleFont, CLR_HDR_TEXT);
	drawText(dc, "Priority queue for Emergency & OPD patients", 26, 40, hFont, CLR_HDR_SUB);

	roundRect(dc, CARD_FORM, CLR_CARD_BG, CLR_CARD_BORDER, 14);
	roundRect(dc, CARD_LIST, CLR_CARD_BG, CLR_CARD_BORDER, 14);
	drawText(dc, "Current Queue", 34, 328, hBoldFont, CLR_LABEL);

	EndPaint(hwnd, &ps);
}

// Flat rounded button (BS_OWNERDRAW)
void drawButton(const DRAWITEMSTRUCT* di) {
	HDC dc = di->hDC;
	RECT r = di->rcItem;
	FillRect(dc, &r, hCardBrush);   // corners match the card behind the button

	COLORREF base = (di->CtlID == ID_ADD) ? CLR_BTN_ADD : CLR_BTN_CALL;
	if (di->itemState & ODS_SELECTED) base = darker(base);
	roundRect(dc, r, base, base, 10);

	char text[64];
	GetWindowTextA(di->hwndItem, text, sizeof text);
	SetBkMode(dc, TRANSPARENT);
	SetTextColor(dc, CLR_BTN_TEXT);
	HGDIOBJ oldFont = SelectObject(dc, hBoldFont);
	DrawTextA(dc, text, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
	SelectObject(dc, oldFont);

	if (di->itemState & ODS_FOCUS) {
		InflateRect(&r, -4, -4);
		DrawFocusRect(dc, &r);
	}
}

// ================= Controls =================
BOOL CALLBACK SetFontProc(HWND child, LPARAM font) {
	SendMessageA(child, WM_SETFONT, (WPARAM)font, TRUE);
	return TRUE;
}

HWND make(HWND parent, const char* cls, const char* text, DWORD style,
	int x, int y, int w, int h, int id = 0, DWORD exStyle = 0) {
	return CreateWindowExA(exStyle, cls, text, WS_CHILD | WS_VISIBLE | style, x, y, w, h,
		parent, (HMENU)(INT_PTR)id, GetModuleHandleA(NULL), NULL);
}

void createFonts() {
	NONCLIENTMETRICSA ncm = {};
	ncm.cbSize = sizeof(ncm);
	SystemParametersInfoA(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0);
	LOGFONTA lf = ncm.lfMessageFont;              // Segoe UI
	hFont = CreateFontIndirectA(&lf);
	lf.lfWeight = FW_SEMIBOLD;
	hBoldFont = CreateFontIndirectA(&lf);
	lf.lfWeight = FW_BOLD;
	lf.lfHeight = -24;
	hTitleFont = CreateFontIndirectA(&lf);
}

// Empty field -> auto value. Returns false on invalid input.
bool readArrival(int& out) {
	char buf[16];
	GetWindowTextA(hTime, buf, sizeof buf);
	if (buf[0] == '\0') { out = nextArrival; return true; }

	char* end;
	errno = 0;
	long v = strtol(buf, &end, 10);
	if (errno != 0 || *end != '\0' || v < 0 || v > MAX_ARRIVAL) return false;
	out = (int)v;
	return true;
}

void onAdd(HWND hwnd) {
	int tim;
	if (!readArrival(tim)) {
		MessageBoxA(hwnd, "Arrival time must be a number between 0 and 999999.",
			"Invalid data", MB_ICONWARNING);
		SetFocus(hTime);
		return;
	}
	int sel = (int)SendMessageA(hType, CB_GETCURSEL, 0, 0);
	if (sel < 0 || sel >= TYPE_COUNT) return;

	currentDept().add_patient((PatientType)sel, tim);
	if (tim >= nextArrival) nextArrival = tim + 1;

	SetWindowTextA(hTime, "");
	SetWindowTextA(hStatus, "Patient added.");
	refresh();
	SetFocus(hTime);
}

void onCall() {
	string m;
	SetWindowTextA(hStatus, currentDept().call_patient(m) ? m.c_str() : "No patients to call.");
	refresh();
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
	switch (msg) {

	case WM_CREATE: {
		createFonts();

		make(hwnd, "STATIC", "Department", 0, 36, 104, 100, 20);
		hDept = make(hwnd, "COMBOBOX", "", CBS_DROPDOWNLIST | WS_TABSTOP, 140, 100, 200, 200, ID_DEPT);
		SendMessageA(hDept, CB_ADDSTRING, 0, (LPARAM)"Emergency");
		SendMessageA(hDept, CB_ADDSTRING, 0, (LPARAM)"OPD");
		SendMessageA(hDept, CB_SETCURSEL, 0, 0);
		hCount = make(hwnd, "STATIC", "", SS_LEFT, 360, 104, 160, 20);

		make(hwnd, "STATIC", "Patient type", 0, 36, 140, 100, 20);
		hType = make(hwnd, "COMBOBOX", "", CBS_DROPDOWNLIST | WS_TABSTOP, 140, 136, 200, 200, ID_TYPE);
		for (int i = 0; i < TYPE_COUNT; ++i)
			SendMessageA(hType, CB_ADDSTRING, 0, (LPARAM)TYPE_NAMES[i]);
		SendMessageA(hType, CB_SETCURSEL, 0, 0);

		make(hwnd, "STATIC", "Arrival time", 0, 36, 176, 100, 20);
		hTime = make(hwnd, "EDIT", "", ES_NUMBER | WS_TABSTOP, 140, 172, 200, 24, ID_TIME, WS_EX_CLIENTEDGE);
		SendMessageA(hTime, EM_LIMITTEXT, 6, 0);
		hHint = make(hwnd, "STATIC", "(leave empty = auto)", 0, 352, 176, 170, 20);

		make(hwnd, "BUTTON", "+  Add Patient", BS_OWNERDRAW | WS_TABSTOP, 36, 214, 150, 36, ID_ADD);
		make(hwnd, "BUTTON", "Call Next Patient  >", BS_OWNERDRAW | WS_TABSTOP, 198, 214, 170, 36, ID_CALL);

		hStatus = make(hwnd, "STATIC", "Ready.", SS_LEFT, 36, 264, 470, 22);

		hList = make(hwnd, WC_LISTVIEWA, "", LVS_REPORT | LVS_SINGLESEL | WS_TABSTOP,
			32, 356, 480, 224, ID_LIST);
		SendMessageA(hList, LVM_SETEXTENDEDLISTVIEWSTYLE, 0, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);

		LVCOLUMNA col = {};
		col.mask = LVCF_TEXT | LVCF_WIDTH;
		col.cx = 60;  col.pszText = (char*)"#";
		SendMessageA(hList, LVM_INSERTCOLUMNA, 0, (LPARAM)&col);
		col.cx = 220; col.pszText = (char*)"Type";
		SendMessageA(hList, LVM_INSERTCOLUMNA, 1, (LPARAM)&col);
		col.cx = 176; col.pszText = (char*)"Arrival Time";
		SendMessageA(hList, LVM_INSERTCOLUMNA, 2, (LPARAM)&col);

		EnumChildWindows(hwnd, SetFontProc, (LPARAM)hFont);
		SendMessageA(hStatus, WM_SETFONT, (WPARAM)hBoldFont, TRUE);
		SendMessageA(hCount, WM_SETFONT, (WPARAM)hBoldFont, TRUE);

		refresh();
		SetFocus(hTime);
		return 0;
	}

	case WM_PAINT:
		paintWindow(hwnd);
		return 0;

	case WM_COMMAND:
		switch (LOWORD(wp)) {
		case ID_DEPT:
			if (HIWORD(wp) == CBN_SELCHANGE) refresh();
			break;
		case IDOK:      // Enter key (via IsDialogMessage)
		case ID_ADD:
			onAdd(hwnd);
			break;
		case ID_CALL:
			onCall();
			break;
		}
		return 0;

	case WM_DRAWITEM: {
		LPDRAWITEMSTRUCT di = (LPDRAWITEMSTRUCT)lp;
		if (di->CtlType == ODT_BUTTON) { drawButton(di); return TRUE; }
		break;
	}

	case WM_CTLCOLORSTATIC: {   // labels sit on the white card
		HDC dc = (HDC)wp;
		HWND ctl = (HWND)lp;
		SetBkMode(dc, TRANSPARENT);
		SetTextColor(dc, ctl == hStatus ? CLR_STATUS :
			ctl == hCount ? CLR_COUNT :
			ctl == hHint ? CLR_HINT : CLR_LABEL);
		return (LRESULT)hCardBrush;
	}

	case WM_NOTIFY: {
		LPNMHDR nh = (LPNMHDR)lp;
		if (nh->idFrom == ID_LIST && nh->code == NM_CUSTOMDRAW) {
			LPNMLVCUSTOMDRAW cd = (LPNMLVCUSTOMDRAW)lp;
			if (cd->nmcd.dwDrawStage == CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
			if (cd->nmcd.dwDrawStage == CDDS_ITEMPREPAINT) {
				LPARAM t = cd->nmcd.lItemlParam;
				if (t >= 0 && t < TYPE_COUNT) {
					cd->clrText = TYPE_COLORS[t];
					cd->clrTextBk = TYPE_BG[t];
				}
				return CDRF_DODEFAULT;
			}
		}
		break;
	}

	case WM_DESTROY:
		DeleteObject(hFont);
		DeleteObject(hBoldFont);
		DeleteObject(hTitleFont);
		PostQuitMessage(0);
		return 0;
	}
	return DefWindowProcA(hwnd, msg, wp, lp);
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int show) {
	INITCOMMONCONTROLSEX ic = { sizeof(ic), ICC_LISTVIEW_CLASSES };
	InitCommonControlsEx(&ic);

	hPageBrush = CreateSolidBrush(CLR_PAGE_BG);
	hCardBrush = CreateSolidBrush(CLR_CARD_BG);

	WNDCLASSA wc = {};
	wc.lpfnWndProc = WndProc;
	wc.hInstance = hInst;
	wc.lpszClassName = "HospitalQueueWnd";
	wc.hbrBackground = hPageBrush;
	wc.hCursor = LoadCursor(NULL, IDC_ARROW);
	RegisterClassA(&wc);

	// Size the window so the client area is exactly CLIENT_W x CLIENT_H
	DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
	RECT wr = { 0, 0, CLIENT_W, CLIENT_H };
	AdjustWindowRect(&wr, style, FALSE);

	HWND hwnd = CreateWindowExA(WS_EX_CONTROLPARENT, "HospitalQueueWnd", "Hospital Queue System",
		style, CW_USEDEFAULT, CW_USEDEFAULT, wr.right - wr.left, wr.bottom - wr.top,
		NULL, NULL, hInst, NULL);
	ShowWindow(hwnd, show);

	MSG m;
	while (GetMessageA(&m, NULL, 0, 0)) {
		if (!IsDialogMessageA(hwnd, &m)) {   // enables Tab / Enter navigation
			TranslateMessage(&m);
			DispatchMessageA(&m);
		}
	}
	DeleteObject(hPageBrush);
	DeleteObject(hCardBrush);
	return 0;
}