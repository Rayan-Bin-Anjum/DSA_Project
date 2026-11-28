
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <algorithm>
using std::min;     // gdiplus.h expects min/max when NOMINMAX is defined
using std::max;
#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <commctrl.h>
#include <sstream>
#include <cstdlib>
#include "visulizer.h"

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "gdiplus.lib")
#pragma comment(linker, "/SUBSYSTEM:WINDOWS")
#pragma comment(linker,"\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

class GdiPlusGfx : public Gfx
{
private:
	Gdiplus::Graphics& g_;

	static Gdiplus::Color C(const Col& c) { return Gdiplus::Color((BYTE)c.a, (BYTE)c.r, (BYTE)c.g, (BYTE)c.b); }

	static std::wstring Wide(const std::string& s)
	{
		if (s.empty()) return L"";
		int n = MultiByteToWideChar(CP_ACP, 0, s.c_str(), (int)s.size(), nullptr, 0);
		std::wstring w(n, L'\0');
		MultiByteToWideChar(CP_ACP, 0, s.c_str(), (int)s.size(), &w[0], n);
		return w;
	}

	static void rrPath(Gdiplus::GraphicsPath& p, float x, float y, float w, float h, float r)
	{
		if (r <= 0.5f) { p.AddRectangle(Gdiplus::RectF(x, y, w, h)); return; }
		float d = std::min(2 * r, std::min(w, h));
		p.AddArc(x, y, d, d, 180, 90);
		p.AddArc(x + w - d, y, d, d, 270, 90);
		p.AddArc(x + w - d, y + h - d, d, d, 0, 90);
		p.AddArc(x, y + h - d, d, d, 90, 90);
		p.CloseFigure();
	}

	static BYTE mix(int a, int b, float t) { return (BYTE)std::max(0, std::min(255, (int)(a + (b - a) * t))); }

public:
	explicit GdiPlusGfx(Gdiplus::Graphics& gr) : g_(gr)
	{
		g_.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
		g_.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAlias);
	}

	void rrect(float x, float y, float w, float h, float rad, Col fill, Col line, float lw)
	{
		Gdiplus::GraphicsPath path;
		rrPath(path, x, y, w, h, rad);
		if (fill.a > 0) { Gdiplus::SolidBrush b(C(fill)); g_.FillPath(&b, &path); }
		if (line.a > 0 && lw > 0) { Gdiplus::Pen p(C(line), lw); g_.DrawPath(&p, &path); }
	}

	void line(float x1, float y1, float x2, float y2, Col c, float w)
	{
		Gdiplus::Pen p(C(c), w);
		p.SetStartCap(Gdiplus::LineCapRound);
		p.SetEndCap(Gdiplus::LineCapRound);
		g_.DrawLine(&p, x1, y1, x2, y2);
	}

	void sphere(float cx, float cy, float r, Col c)
	{
		{   // soft contact shadow
			Gdiplus::SolidBrush sh(Gdiplus::Color(70, 0, 0, 0));
			g_.FillEllipse(&sh, cx - r * 0.9f, cy + r * 0.78f, r * 1.8f, r * 0.45f);
		}
		Gdiplus::GraphicsPath path;
		path.AddEllipse(cx - r, cy - r, 2 * r, 2 * r);
		Gdiplus::PathGradientBrush pg(&path);
		pg.SetCenterPoint(Gdiplus::PointF(cx - r * 0.32f, cy - r * 0.38f));
		pg.SetCenterColor(Gdiplus::Color(255, mix(c.r, 255, 0.55f), mix(c.g, 255, 0.55f), mix(c.b, 255, 0.55f)));
		Gdiplus::Color surround(255, mix(c.r, 0, 0.55f), mix(c.g, 0, 0.55f), mix(c.b, 0, 0.55f));
		INT count = 1;
		pg.SetSurroundColors(&surround, &count);
		g_.FillEllipse(&pg, cx - r, cy - r, 2 * r, 2 * r);
		Gdiplus::SolidBrush hl(Gdiplus::Color(60, 255, 255, 255));   // glossy highlight
		g_.FillEllipse(&hl, cx - r * 0.55f, cy - r * 0.8f, r * 0.8f, r * 0.45f);
	}

	void ring(float cx, float cy, float r, Col c, float w)
	{
		Gdiplus::Pen glow(Gdiplus::Color(70, (BYTE)c.r, (BYTE)c.g, (BYTE)c.b), w + 5);
		g_.DrawEllipse(&glow, cx - r, cy - r, 2 * r, 2 * r);
		Gdiplus::Pen p(C(c), w);
		g_.DrawEllipse(&p, cx - r, cy - r, 2 * r, 2 * r);
	}

	void text(float x, float y, const std::string& s, float px, Col c, bool bold, int align)
	{
		Gdiplus::FontFamily ff(L"Segoe UI");
		Gdiplus::Font font(&ff, px, bold ? Gdiplus::FontStyleBold : Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
		Gdiplus::StringFormat sf(Gdiplus::StringFormatFlagsNoWrap);
		sf.SetAlignment(align == 0 ? Gdiplus::StringAlignmentNear : (align == 1 ? Gdiplus::StringAlignmentCenter : Gdiplus::StringAlignmentFar));
		sf.SetLineAlignment(Gdiplus::StringAlignmentCenter);
		Gdiplus::SolidBrush br(C(c));
		std::wstring w = Wide(s);
		g_.DrawString(w.c_str(), (INT)w.size(), &font, Gdiplus::PointF(x, y), &sf, &br);
	}
};

// ------------------------------------------------------------
// The same objects the old console main() used to create
// ------------------------------------------------------------
class CoutCapture   // redirects cout into a string while alive
{
private:
	ostringstream buf_;
	streambuf* old_;
public:
	CoutCapture() : old_(cout.rdbuf(buf_.rdbuf())) {}
	~CoutCapture() { cout.rdbuf(old_); }
	string str() const { return buf_.str(); }
};

static HashTable   g_table(16);
static ActionQueue g_queue;
static UrgencyHeap g_heap(8);
static MoistureBST g_bst;
static MoistureAVL g_avl;
static FarmGraph   g_graph(6);
static Structures  g_s = { g_table, g_queue, g_heap, g_bst, g_avl, g_graph };
static VizHighlight g_hi;

// ------------------------------------------------------------
// Window layout
// ------------------------------------------------------------
enum {
	ID_FIELD = 101, ID_CROP, ID_MOIST, ID_TEMP, ID_ADD,
	ID_LOOKUP, ID_THRESH, ID_DRY, ID_BFSSTART, ID_BFS,
	ID_ALL, ID_SORTED, ID_URGENT, ID_FIFO, ID_CLEAR, ID_OUT
};

static const int WIN_W = 1280, WIN_H = 680;
static const int CANVAS_X = 316, CANVAS_Y = 64, CANVAS_W = 948, CANVAS_H = 458;

static HWND   g_hMain = nullptr, g_hOut = nullptr;
static string g_log;
static HBRUSH g_bgBrush = nullptr, g_outBrush = nullptr;
static HFONT  g_fUI = nullptr, g_fBold = nullptr, g_fMono = nullptr, g_fTitle = nullptr, g_fSub = nullptr;

// ---------- small helpers ----------
static string trimStr(const string& s)
{
	size_t a = s.find_first_not_of(" \t\r\n");
	if (a == string::npos) return "";
	size_t b = s.find_last_not_of(" \t\r\n");
	return s.substr(a, b - a + 1);
}

static string getText(int id)
{
	char buf[256];
	GetWindowTextA(GetDlgItem(g_hMain, id), buf, 256);
	return trimStr(buf);
}

static bool parseDouble(const string& s, double& v)
{
	if (s.empty()) return false;
	char* end = nullptr;
	v = strtod(s.c_str(), &end);
	return *end == '\0';
}

static void warnBox(const char* msg)
{
	MessageBoxA(g_hMain, msg, "AgriSense", MB_OK | MB_ICONWARNING);
}

static string toCRLF(const string& s)
{
	string r;
	r.reserve(s.size() + 64);
	for (size_t i = 0; i < s.size(); i++)
	{
		if (s[i] == '\n') r += "\r\n";
		else r += s[i];
	}
	return r;
}

static void appendLog(const string& title, const string& body)
{
	g_log += "> " + title + "\n" + body;
	if (!body.empty() && body[body.size() - 1] != '\n') g_log += "\n";
	g_log += "\n";
	string w = toCRLF(g_log);
	SetWindowTextA(g_hOut, w.c_str());
	int len = GetWindowTextLengthA(g_hOut);
	SendMessageA(g_hOut, EM_SETSEL, len, len);
	SendMessageA(g_hOut, EM_SCROLLCARET, 0, 0);
}

static void refreshViz()
{
	RECT rc = { CANVAS_X, CANVAS_Y, CANVAS_X + CANVAS_W, CANVAS_Y + CANVAS_H };
	InvalidateRect(g_hMain, &rc, FALSE);
}

// ---------- control creation ----------
static HWND mkLabel(const char* t, int x, int y, int w, int h, HFONT f)
{
	HWND c = CreateWindowExA(0, "STATIC", t, WS_CHILD | WS_VISIBLE, x, y, w, h, g_hMain, nullptr, nullptr, nullptr);
	SendMessageA(c, WM_SETFONT, (WPARAM)f, TRUE);
	return c;
}

static HWND mkEdit(int id, const char* init, int x, int y, int w, int h)
{
	HWND c = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", init, WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
		x, y, w, h, g_hMain, (HMENU)(INT_PTR)id, nullptr, nullptr);
	SendMessageA(c, WM_SETFONT, (WPARAM)g_fUI, TRUE);
	return c;
}

static HWND mkButton(int id, const char* t, int x, int y, int w, int h)
{
	HWND c = CreateWindowExA(0, "BUTTON", t, WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
		x, y, w, h, g_hMain, (HMENU)(INT_PTR)id, nullptr, nullptr);
	SendMessageA(c, WM_SETFONT, (WPARAM)g_fUI, TRUE);
	return c;
}

static void buildUI()
{
	const int X = 16, W = 284;

	mkLabel("1. ADD / UPDATE SENSOR READING", X, 72, W, 20, g_fBold);
	mkLabel("Field ID", X, 104, 90, 22, g_fUI);     mkEdit(ID_FIELD, "F-106", X + 100, 100, 184, 26);
	mkLabel("Crop", X, 136, 90, 22, g_fUI);         mkEdit(ID_CROP, "Tomato", X + 100, 132, 184, 26);
	mkLabel("Moisture %", X, 168, 90, 22, g_fUI);   mkEdit(ID_MOIST, "27.5", X + 100, 164, 184, 26);
	mkLabel("Temp (C)", X, 200, 90, 22, g_fUI);     mkEdit(ID_TEMP, "34.0", X + 100, 196, 184, 26);
	mkButton(ID_ADD, "Add / Update Reading", X, 234, W, 34);

	mkLabel("2. QUERIES", X, 284, W, 20, g_fBold);
	mkButton(ID_LOOKUP, "Lookup Field (uses Field ID above)", X, 312, W, 32);
	mkLabel("Moisture <", X, 358, 84, 22, g_fUI);   mkEdit(ID_THRESH, "40", X + 84, 354, 56, 26);
	mkButton(ID_DRY, "Find Dry Fields", X + 148, 352, 136, 30);
	mkLabel("BFS start", X, 394, 84, 22, g_fUI);    mkEdit(ID_BFSSTART, "Pump-1", X + 84, 390, 56, 26);
	mkButton(ID_BFS, "BFS Traversal", X + 148, 388, 136, 30);

	mkLabel("3. PRINT TO CONSOLE", X, 432, W, 20, g_fBold);
	mkButton(ID_ALL, "View All Fields (Hash Table)", X, 460, W, 32);
	mkButton(ID_SORTED, "Sorted by Moisture (BST & AVL)", X, 500, W, 32);

	mkLabel("4. DISPATCH ACTIONS", X, 548, W, 20, g_fBold);
	mkButton(ID_URGENT, "Urgent (Heap)", X, 576, 138, 34);
	mkButton(ID_FIFO, "Next (Queue)", X + 146, 576, 138, 34);

	mkButton(ID_CLEAR, "Clear Output", X, 622, W, 32);

	g_hOut = CreateWindowExA(WS_EX_CLIENTEDGE, "EDIT", "",
		WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL,
		CANVAS_X, 534, CANVAS_W, 130, g_hMain, (HMENU)(INT_PTR)ID_OUT, nullptr, nullptr);
	SendMessageA(g_hOut, WM_SETFONT, (WPARAM)g_fMono, TRUE);
	SendMessageA(g_hOut, EM_LIMITTEXT, 4000000, 0);
}

// ---------- sample data (same as the old console main) ----------
static void loadSampleData()
{
	CoutCapture cap;
	cout << "Loading sample fields...\n";
	recordFieldReading("F-101", "Wheat", 24.5, 31.0, g_table, g_queue, g_heap, g_bst, g_avl);
	recordFieldReading("F-102", "Corn", 52.0, 29.5, g_table, g_queue, g_heap, g_bst, g_avl);
	recordFieldReading("F-103", "Rice", 84.0, 30.0, g_table, g_queue, g_heap, g_bst, g_avl);
	recordFieldReading("F-104", "Cotton", 38.0, 38.5, g_table, g_queue, g_heap, g_bst, g_avl);
	recordFieldReading("F-105", "Barley", 19.0, 33.0, g_table, g_queue, g_heap, g_bst, g_avl);

	g_graph.setLabel(0, "Pump-1");
	g_graph.setLabel(1, "F-101");
	g_graph.setLabel(2, "F-102");
	g_graph.setLabel(3, "F-103");
	g_graph.setLabel(4, "F-104");
	g_graph.setLabel(5, "F-105");
	g_graph.connect("Pump-1", "F-101", true);
	g_graph.connect("Pump-1", "F-102", true);
	g_graph.connect("F-102", "F-103", true);
	g_graph.connect("F-103", "F-104", true);
	g_graph.connect("F-104", "F-105", true);

	appendLog("System start", cap.str());
	g_hi = VizHighlight();
	g_hi.note = "Sample data loaded: 5 fields. A gold ring marks the node affected by your last action.";
}

// ---------- button actions (same logic as the old menu + visual highlight) ----------
static void onAdd()
{
	string id = getText(ID_FIELD), crop = getText(ID_CROP);
	double moisture = 0, temp = 0;
	if (id.empty() || crop.empty()) { warnBox("Please enter both Field ID and Crop."); return; }
	if (!parseDouble(getText(ID_MOIST), moisture) || moisture < 0 || moisture > 100)
	{
		warnBox("Moisture must be a number between 0 and 100.");
		return;
	}
	if (!parseDouble(getText(ID_TEMP), temp)) { warnBox("Temperature must be a number."); return; }

	CoutCapture cap;
	recordFieldReading(id, crop, moisture, temp, g_table, g_queue, g_heap, g_bst, g_avl);
	appendLog("Add / update field reading", cap.str());

	g_hi = VizHighlight();
	g_hi.ids.insert(id);
	g_hi.note = "Recorded " + id + ": Hash Table, BST and AVL updated; Queue and Heap get the action if one is needed (gold ring).";
	refreshViz();
}

static void onLookup()
{
	string id = getText(ID_FIELD);
	if (id.empty()) { warnBox("Enter a Field ID to look up."); return; }
	ostringstream o;
	FieldStatus* f = g_table.get(id);
	g_hi = VizHighlight();
	if (f == nullptr)
	{
		o << "  Field not found.\n";
		g_hi.note = "Hash lookup: " + id + " not found.";
	}
	else
	{
		o << "  " << f->id << " | " << f->crop << " | moisture=" << f->moisture_pct << "% | temp=" << f->temp_c << "C | action=" << f->last_action << "\n";
		g_hi.ids.insert(id);
		g_hi.note = "Hash lookup: " + id + " found in bucket " + std::to_string(g_table.hashKey(id)) + " (O(1) access).";
	}
	appendLog("Lookup field " + id, o.str());
	refreshViz();
}

static void onViewAll()
{
	CoutCapture cap;
	cout << "All fields (" << g_table.size() << "):\n";
	g_table.printAll();
	appendLog("View all fields", cap.str());
	g_hi = VizHighlight();
	g_hi.note = "All fields printed to the console below.";
	refreshViz();
}

static void onSorted()
{
	CoutCapture cap;
	cout << "BST (in-order):\n";
	g_bst.printSortedByMoisture();
	cout << "AVL (in-order):\n";
	g_avl.printSortedByMoisture();
	cout << "AVL height: " << g_avl.treeHeight() << "\n";
	appendLog("Fields sorted by moisture", cap.str());
	g_hi = VizHighlight();
	g_hi.note = "In-order traversal of BST and AVL gives the same sorted list - compare the two tree shapes above.";
	refreshViz();
}

static void onDry()
{
	double limit = 0;
	if (!parseDouble(getText(ID_THRESH), limit)) { warnBox("Moisture threshold must be a number."); return; }
	CoutCapture cap;
	cout << "Fields below " << limit << "%:\n";
	g_bst.printDryFieldsBelow(limit);
	appendLog("Dry field query", cap.str());
	g_hi = VizHighlight();
	g_hi.ids = viz::idsBelow(g_s, limit);
	g_hi.note = "Dry fields below " + viz::num1(limit) + "%: " + std::to_string(g_hi.ids.size()) + " found (gold rings) - BST range query.";
	refreshViz();
}

static void onUrgent()
{
	ostringstream o;
	ActionItem item;
	g_hi = VizHighlight();
	if (g_heap.popMax(item))
	{
		o << "  Most urgent: " << item.field_id << " -> " << item.action << " (u=" << item.urgency << ")\n";
		g_hi.ids.insert(item.field_id);
		g_hi.note = "Dispatched " + item.field_id + " from the Max Heap (urgency " + std::to_string(item.urgency) + ") - highest urgency leaves first.";
	}
	else
	{
		o << "  No pending actions.\n";
		g_hi.note = "The Max Heap is empty - no pending actions.";
	}
	appendLog("Dispatch by urgency (heap)", o.str());
	refreshViz();
}

static void onFifo()
{
	ostringstream o;
	ActionItem item;
	g_hi = VizHighlight();
	if (g_queue.dequeue(item))
	{
		o << "  Next in line: " << item.field_id << " -> " << item.action << " (u=" << item.urgency << ")\n";
		g_hi.ids.insert(item.field_id);
		g_hi.note = "Dequeued " + item.field_id + " from the front of the Queue (first in, first out).";
	}
	else
	{
		o << "  No pending actions.\n";
		g_hi.note = "The Queue is empty - no pending actions.";
	}
	appendLog("Dispatch in arrival order (queue)", o.str());
	refreshViz();
}

static void onBfs()
{
	string start = getText(ID_BFSSTART);
	if (start.empty()) { warnBox("Enter a BFS start node (e.g. Pump-1)."); return; }
	CoutCapture cap;
	cout << "Farm connections:\n";
	g_graph.printConnections();
	g_graph.printReachableFrom(start);
	string printed = cap.str();
	appendLog("Farm connections & BFS", printed);

	g_hi = VizHighlight();
	g_hi.bfs = viz::parseBfs(printed);
	if (g_hi.bfs.empty())
		g_hi.note = "BFS: unknown start node '" + start + "'.";
	else
	{
		g_hi.note = "BFS from " + start + ": ";
		for (size_t i = 0; i < g_hi.bfs.size(); i++) g_hi.note += (i ? " > " : "") + g_hi.bfs[i];
	}
	refreshViz();
}

// ---------- painting ----------
static void paintAll(HWND hwnd)
{
	PAINTSTRUCT ps;
	HDC hdc = BeginPaint(hwnd, &ps);

	// green header bar
	RECT bar = { 0, 0, WIN_W, 56 };
	HBRUSH green = CreateSolidBrush(RGB(34, 120, 60));
	FillRect(hdc, &bar, green);
	DeleteObject(green);
	SetBkMode(hdc, TRANSPARENT);
	SetTextColor(hdc, RGB(255, 255, 255));
	SelectObject(hdc, g_fTitle);
	TextOutA(hdc, 16, 6, "AgriSense v0.5  -  Smart Agriculture", 36);
	SelectObject(hdc, g_fSub);
	SetTextColor(hdc, RGB(200, 235, 210));
	TextOutA(hdc, 18, 36, "Hash Table  |  Queue  |  Max Heap  |  BST  |  AVL Tree  |  Graph (BFS)", 70);

	// visualization canvas (double buffered)
	HDC mem = CreateCompatibleDC(hdc);
	HBITMAP bmp = CreateCompatibleBitmap(hdc, CANVAS_W, CANVAS_H);
	HGDIOBJ oldBmp = SelectObject(mem, bmp);
	{
		Gdiplus::Graphics gr(mem);
		gr.Clear(Gdiplus::Color(255, 8, 32, 27));
		GdiPlusGfx gfx(gr);
		drawDashboard(gfx, g_s, g_hi, (float)CANVAS_W, (float)CANVAS_H);
	}
	BitBlt(hdc, CANVAS_X, CANVAS_Y, CANVAS_W, CANVAS_H, mem, 0, 0, SRCCOPY);
	SelectObject(mem, oldBmp);
	DeleteObject(bmp);
	DeleteDC(mem);

	EndPaint(hwnd, &ps);
}

// ---------- window procedure ----------
static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
	switch (msg)
	{
	case WM_CREATE:
		g_hMain = hwnd;
		buildUI();
		loadSampleData();
		return 0;

	case WM_COMMAND:
		if (HIWORD(wp) == BN_CLICKED)
		{
			switch (LOWORD(wp))
			{
			case ID_ADD:    onAdd(); break;
			case ID_LOOKUP: onLookup(); break;
			case ID_ALL:    onViewAll(); break;
			case ID_SORTED: onSorted(); break;
			case ID_DRY:    onDry(); break;
			case ID_URGENT: onUrgent(); break;
			case ID_FIFO:   onFifo(); break;
			case ID_BFS:    onBfs(); break;
			case ID_CLEAR:
				g_log.clear();
				SetWindowTextA(g_hOut, "");
				break;
			}
		}
		return 0;

	case WM_CTLCOLORSTATIC:
	{
		HDC hdc = (HDC)wp;
		if ((HWND)lp == g_hOut)   // read-only console: dark look
		{
			SetTextColor(hdc, RGB(130, 255, 160));
			SetBkColor(hdc, RGB(24, 28, 32));
			return (LRESULT)g_outBrush;
		}
		SetBkMode(hdc, TRANSPARENT);
		return (LRESULT)g_bgBrush;
	}

	case WM_PAINT:
		paintAll(hwnd);
		return 0;

	case WM_DESTROY:
		PostQuitMessage(0);
		return 0;
	}
	return DefWindowProcA(hwnd, msg, wp, lp);
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int nShow)
{
	InitCommonControls();
	Gdiplus::GdiplusStartupInput gsi;
	ULONG_PTR gdiToken = 0;
	Gdiplus::GdiplusStartup(&gdiToken, &gsi, nullptr);

	g_bgBrush = CreateSolidBrush(RGB(240, 244, 241));
	g_outBrush = CreateSolidBrush(RGB(24, 28, 32));
	g_fUI = CreateFontA(-16, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
	g_fBold = CreateFontA(-16, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
	g_fMono = CreateFontA(-14, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, FIXED_PITCH, "Consolas");
	g_fTitle = CreateFontA(-26, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");
	g_fSub = CreateFontA(-14, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, "Segoe UI");

	WNDCLASSEXA wc = {};
	wc.cbSize = sizeof(wc);
	wc.lpfnWndProc = WndProc;
	wc.hInstance = hInst;
	wc.lpszClassName = "AgriSenseWnd";
	wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
	wc.hbrBackground = g_bgBrush;
	RegisterClassExA(&wc);

	DWORD style = WS_OVERLAPPEDWINDOW & ~WS_THICKFRAME & ~WS_MAXIMIZEBOX;
	RECT rc = { 0, 0, WIN_W, WIN_H };
	AdjustWindowRect(&rc, style, FALSE);
	HWND hwnd = CreateWindowExA(0, "AgriSenseWnd", "AgriSense v0.5 - Smart Agriculture", style,
		CW_USEDEFAULT, CW_USEDEFAULT, rc.right - rc.left, rc.bottom - rc.top,
		nullptr, nullptr, hInst, nullptr);
	ShowWindow(hwnd, nShow);
	UpdateWindow(hwnd);

	MSG msg;
	while (GetMessageA(&msg, nullptr, 0, 0))
	{
		TranslateMessage(&msg);
		DispatchMessageA(&msg);
	}
	Gdiplus::GdiplusShutdown(gdiToken);
	return (int)msg.wParam;
}

// Fallback: works even if the project is set to the Console subsystem.
int main()
{
	HWND con = GetConsoleWindow();
	if (con) ShowWindow(con, SW_HIDE);   // hide the black console window
	system("pause");
	return WinMain(GetModuleHandle(nullptr), nullptr, GetCommandLineA(), SW_SHOWDEFAULT);
}
