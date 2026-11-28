// ============================================================
// Visualizer.h  --  FRONT-END drawing code, developed with AI assistance
// Draws the live state of every data structure (BST, AVL, Heap, Graph,
// Hash Table, Queue). It only READS the structures; it never changes them.
// It does not depend on Windows: it draws through the small Gfx interface.
// ============================================================
#pragma once
#include <iostream>
#include <string>
#include <sstream>
#include <vector>
#include <set>
#include <cmath>
#include <cstdio>
#include <algorithm>

// Read-only access to the internals so DataStructures.h stays untouched.
#define private public
#include "Header1.h"
#undef private

// ---------- tiny drawing interface ----------
struct Col
{
	int r, g, b, a;
	Col(int R = 0, int G = 0, int B = 0, int A = 255) : r(R), g(G), b(B), a(A) {}
};

class Gfx
{
public:
	virtual ~Gfx() {}
	virtual void rrect(float x, float y, float w, float h, float rad, Col fill, Col line, float lw) = 0;
	virtual void line(float x1, float y1, float x2, float y2, Col c, float w) = 0;
	virtual void sphere(float cx, float cy, float r, Col c) = 0;
	virtual void ring(float cx, float cy, float r, Col c, float w) = 0;
	// align: 0 = left, 1 = centre, 2 = right.  (x, y) = anchor, y is the vertical middle.
	virtual void text(float x, float y, const std::string& s, float px, Col c, bool bold, int align) = 0;
};

// ---------- what the dashboard needs ----------
struct Structures
{
	HashTable& table;
	ActionQueue& queue;
	UrgencyHeap& heap;
	MoistureBST& bst;
	MoistureAVL& avl;
	FarmGraph& graph;
};

struct VizHighlight
{
	std::set<std::string> ids;       // nodes to ring in gold
	std::vector<std::string> bfs;    // BFS visit order (numbered badges on the graph)
	std::string note;                // message in the strip at the bottom
};

namespace viz
{
	struct Rc { float x, y, w, h; };

	static Col moistCol(double v)
	{
		static const double st[5] = { 0, 30, 45, 60, 100 };
		static const int cs[5][3] = { { 235,70,60 },{ 245,150,50 },{ 200,215,70 },{ 60,190,100 },{ 60,150,235 } };
		for (int i = 0; i < 4; i++)
		{
			if (v <= st[i + 1])
			{
				double t = (v - st[i]) / (st[i + 1] - st[i]);
				if (t < 0) t = 0;
				return Col((int)(cs[i][0] + (cs[i + 1][0] - cs[i][0]) * t),
					(int)(cs[i][1] + (cs[i + 1][1] - cs[i][1]) * t),
					(int)(cs[i][2] + (cs[i + 1][2] - cs[i][2]) * t));
			}
		}
		return Col(60, 150, 235);
	}

	static Col urgCol(int u)
	{
		double t = (u - 15) / 50.0;
		if (t < 0) t = 0;
		if (t > 1) t = 1;
		return Col((int)(245 + (235 - 245) * t), (int)(195 + (55 - 195) * t), (int)(60 + (70 - 60) * t));
	}

	static std::string num1(double v)
	{
		char b[32];
		if (std::fabs(v - std::floor(v)) < 0.05) snprintf(b, sizeof(b), "%.0f", v);
		else snprintf(b, sizeof(b), "%.1f", v);
		return b;
	}

	static void panel(Gfx& g, Rc r, const std::string& title, const std::string& sub, Col accent)
	{
		g.rrect(r.x, r.y, r.w, r.h, 12, Col(255, 255, 255, 16), Col(255, 255, 255, 60), 1.2f);
		g.rrect(r.x + 12, r.y + 12, 4, 16, 2, accent, accent, 0);
		g.text(r.x + 24, r.y + 20, title, 14, Col(255, 255, 255), true, 0);
		g.text(r.x + r.w - 12, r.y + 20, sub, 11, Col(170, 205, 192), false, 2);
	}

	static void node(Gfx& g, float cx, float cy, float r, Col c, const std::string& l1, const std::string& l2, bool hi)
	{
		if (hi) g.ring(cx, cy, r + 5, Col(255, 215, 70), 3);
		g.sphere(cx, cy, r, c);
		float fit = (2 * r * 0.86f) / ((float)l1.size() * 0.62f);   // shrink long labels to fit inside the sphere
		float p1 = std::max(8.0f, std::min(r * 0.72f, fit)), p2 = std::max(7.0f, r * 0.52f);
		if (l2.empty())
			g.text(cx, cy, l1, p1, Col(255, 255, 255), true, 1);
		else
		{
			g.text(cx, cy - r * 0.22f, l1, p1, Col(255, 255, 255), true, 1);
			g.text(cx, cy + r * 0.45f, l2, p2, Col(235, 245, 240), false, 1);
		}
	}

	static void emptyMsg(Gfx& g, Rc r)
	{
		g.text(r.x + r.w / 2, r.y + r.h / 2 + 10, "(empty)", 13, Col(170, 205, 192), false, 1);
	}

	// ---------- BST / AVL (same drawing code for both) ----------
	struct TN { std::string id; double m; int depth, rank, l, r; };

	template<class N>
	static int flat(const N* n, int depth, std::vector<TN>& v, int& rank)
	{
		if (n == nullptr) return -1;
		int l = flat(n->left, depth + 1, v, rank);
		TN t;
		t.id = n->field_id; t.m = n->moisture_pct; t.depth = depth; t.rank = rank++; t.l = l; t.r = -1;
		int me = (int)v.size();
		v.push_back(t);
		int r = flat(n->right, depth + 1, v, rank);
		v[me].r = r;
		return me;
	}

	static void drawTree(Gfx& g, Rc r, const std::vector<TN>& v, const VizHighlight& h)
	{
		if (v.empty()) { emptyMsg(g, r); return; }
		int n = (int)v.size(), maxD = 0;
		for (size_t i = 0; i < v.size(); i++) maxD = std::max(maxD, v[i].depth);
		float top = r.y + 44, availH = r.h - 44 - 10, availW = r.w - 20;
		float dx = std::min(62.0f, availW / n);
		float rad = std::max(11.0f, std::min(18.0f, dx * 0.52f));
		float lh = (maxD == 0) ? 0.0f : std::min(56.0f, (availH - 2 * rad) / maxD);
		float x0 = r.x + (r.w - dx * n) / 2;
		std::vector<float> X(n), Y(n);
		for (int i = 0; i < n; i++) { X[i] = x0 + (v[i].rank + 0.5f) * dx; Y[i] = top + rad + v[i].depth * lh; }
		for (int i = 0; i < n; i++)
		{
			if (v[i].l >= 0) g.line(X[i], Y[i], X[v[i].l], Y[v[i].l], Col(140, 235, 190, 210), 2.2f);
			if (v[i].r >= 0) g.line(X[i], Y[i], X[v[i].r], Y[v[i].r], Col(140, 235, 190, 210), 2.2f);
		}
		for (int i = 0; i < n; i++)
			node(g, X[i], Y[i], rad, moistCol(v[i].m), num1(v[i].m), v[i].id, h.ids.count(v[i].id) > 0);
	}

	// ---------- Max heap ----------
	static void drawHeap(Gfx& g, Rc r, const Structures& s, const VizHighlight& h)
	{
		int n = s.heap.size_;
		if (n == 0) { emptyMsg(g, r); return; }
		int show = std::min(n, 15), levels = 0;
		while ((1 << levels) - 1 < show) levels++;
		float top = r.y + 44, availH = r.h - 44 - 10;
		float rad = (levels >= 4) ? 15.0f : 18.0f;
		float lh = (levels > 1) ? std::min(56.0f, (availH - 2 * rad) / (levels - 1)) : 0.0f;
		std::vector<float> X(show), Y(show);
		for (int i = 0; i < show; i++)
		{
			int lvl = 0;
			while ((1 << (lvl + 1)) - 1 <= i) lvl++;
			int first = (1 << lvl) - 1, k = i - first, cnt = 1 << lvl;
			X[i] = r.x + 14 + (r.w - 28) * ((k + 0.5f) / cnt);
			Y[i] = top + rad + lvl * lh;
		}
		for (int i = 1; i < show; i++)
			g.line(X[(i - 1) / 2], Y[(i - 1) / 2], X[i], Y[i], Col(255, 170, 140, 210), 2.2f);
		for (int i = 0; i < show; i++)
		{
			const ActionItem& it = s.heap.data_[i];
			node(g, X[i], Y[i], rad, urgCol(it.urgency), std::to_string(it.urgency), it.field_id, h.ids.count(it.field_id) > 0);
		}
		if (n > show)
			g.text(r.x + r.w - 12, r.y + r.h - 12, "+" + std::to_string(n - show) + " more", 11, Col(170, 205, 192), false, 2);
	}

	// ---------- Graph (circle layout) ----------
	static void drawGraph(Gfx& g, Rc r, const Structures& s, const VizHighlight& h)
	{
		std::vector<int> idx;
		for (int i = 0; i < s.graph.num_nodes_; i++)
			if (!s.graph.labels_[i].empty()) idx.push_back(i);
		int m = (int)idx.size();
		if (m == 0) { emptyMsg(g, r); return; }
		float cx = r.x + r.w / 2, cy = r.y + 44 + (r.h - 54) / 2;
		float Rx = r.w * 0.35f, Ry = (r.h - 54) / 2 - 24;   // ellipse layout: more room sideways
		std::vector<float> X(s.graph.num_nodes_, 0), Y(s.graph.num_nodes_, 0);
		for (int k = 0; k < m; k++)
		{
			double ang = -3.14159265 / 2 + 2 * 3.14159265 * k / m;
			X[idx[k]] = cx + Rx * (float)std::cos(ang);
			Y[idx[k]] = cy + Ry * (float)std::sin(ang);
		}
		std::set<std::pair<int, int> > done;
		for (int k = 0; k < m; k++)
		{
			int i = idx[k];
			for (FarmGraph::EdgeNode* e = s.graph.adj_[i]; e != nullptr; e = e->next)
			{
				int a = std::min(i, e->to), b = std::max(i, e->to);
				if (done.count(std::make_pair(a, b))) continue;
				done.insert(std::make_pair(a, b));
				g.line(X[i], Y[i], X[e->to], Y[e->to], Col(140, 215, 255, 210), 2.2f);
			}
		}
		float rad = 20;
		for (int k = 0; k < m; k++)
		{
			int i = idx[k];
			const std::string& lab = s.graph.labels_[i];
			FieldStatus* f = s.table.get(lab);
			bool pump = (f == nullptr);
			Col c = pump ? Col(60, 140, 235) : moistCol(f->moisture_pct);
			node(g, X[i], Y[i], rad, c, lab, pump ? "" : num1(f->moisture_pct) + "%", h.ids.count(lab) > 0);
			for (size_t b = 0; b < h.bfs.size(); b++)
			{
				if (h.bfs[b] != lab) continue;
				g.sphere(X[i] + rad * 0.85f, Y[i] - rad * 0.85f, 9, Col(255, 205, 70));
				g.text(X[i] + rad * 0.85f, Y[i] - rad * 0.85f, std::to_string(b + 1), 10, Col(40, 30, 0), true, 1);
			}
		}
	}

	// ---------- Hash table (non-empty buckets) ----------
	static void drawHash(Gfx& g, Rc r, const Structures& s, const VizHighlight& h)
	{
		std::vector<int> rows;
		for (int i = 0; i < s.table.capacity_; i++)
			if (s.table.buckets_[i] != nullptr) rows.push_back(i);
		if (rows.empty()) { emptyMsg(g, r); return; }
		float top = r.y + 40, availH = r.h - 40 - 8;
		float rh = std::min(30.0f, availH / (float)rows.size());
		float ch = rh * 0.78f;
		for (size_t k = 0; k < rows.size(); k++)
		{
			float y = top + (k + 0.5f) * rh;
			g.rrect(r.x + 14, y - ch / 2, 34, ch, 6, Col(255, 205, 90), Col(255, 255, 255, 120), 1);
			g.text(r.x + 31, y, std::to_string(rows[k]), std::min(12.0f, ch * 0.7f), Col(40, 30, 0), true, 1);
			float x = r.x + 62;
			int shown = 0;
			for (HashTable::Node* nd = s.table.buckets_[rows[k]]; nd != nullptr; nd = nd->next)
			{
				if (shown == 4) { g.text(x, y, "...", 11, Col(170, 205, 192), false, 0); break; }
				if (shown > 0) g.line(x - 10, y, x, y, Col(255, 215, 120), 2);
				bool hi = h.ids.count(nd->key) > 0;
				g.rrect(x, y - ch / 2, 58, ch, 6, moistCol(nd->value.moisture_pct), hi ? Col(255, 215, 70) : Col(255, 255, 255, 120), hi ? 2.5f : 1);
				g.text(x + 29, y, nd->key, std::min(11.0f, ch * 0.72f), Col(10, 30, 25), true, 1);
				x += 70;
				shown++;
			}
		}
	}

	// ---------- Queue ----------
	static void drawQueue(Gfx& g, Rc r, const Structures& s, const VizHighlight& h)
	{
		std::vector<ActionItem> items;
		for (ActionQueue::QNode* q = s.queue.front_; q != nullptr; q = q->next) items.push_back(q->item);
		if (items.empty()) { emptyMsg(g, r); return; }
		int n = (int)items.size(), show = std::min(n, 6);
		float gap = 14, cw = std::min(60.0f, (r.w - 28 - gap * (show - 1)) / show), chh = 44;
		float totalW = show * cw + (show - 1) * gap, x0 = r.x + (r.w - totalW) / 2, y = r.y + 44 + (r.h - 44) / 2 - 8;
		for (int i = 0; i < show; i++)
		{
			float x = x0 + i * (cw + gap);
			bool hi = h.ids.count(items[i].field_id) > 0;
			g.rrect(x, y - chh / 2, cw, chh, 8, urgCol(items[i].urgency), hi ? Col(255, 215, 70) : Col(255, 255, 255, 140), hi ? 3.0f : 1.2f);
			g.text(x + cw / 2, y - 7, items[i].field_id, 11, Col(10, 30, 25), true, 1);
			g.text(x + cw / 2, y + 10, "u=" + std::to_string(items[i].urgency), 10, Col(10, 30, 25), false, 1);
			if (i + 1 < show) g.text(x + cw + gap / 2, y, ">", 14, Col(220, 190, 255), true, 1);
		}
		g.text(x0 + cw / 2, y + chh / 2 + 16, "FRONT", 10, Col(255, 205, 120), true, 1);
		g.text(x0 + (show - 1) * (cw + gap) + cw / 2, y + chh / 2 + 16, "REAR", 10, Col(150, 235, 190), true, 1);
		if (n > show)
			g.text(r.x + r.w - 12, r.y + r.h - 12, "+" + std::to_string(n - show) + " more", 11, Col(170, 205, 192), false, 2);
	}

	// ---------- helpers used by the GUI ----------
	static std::set<std::string> idsBelow(const Structures& s, double limit)
	{
		std::vector<TN> v;
		int rank = 0;
		flat(s.avl.root_, 0, v, rank);
		std::set<std::string> out;
		for (size_t i = 0; i < v.size(); i++)
			if (v[i].m < limit) out.insert(v[i].id);
		return out;
	}

	// Reads the node order out of the text printed by FarmGraph::printReachableFrom
	static std::vector<std::string> parseBfs(const std::string& printed)
	{
		std::vector<std::string> order;
		size_t p = printed.find("BFS from");
		if (p == std::string::npos) return order;
		p = printed.find(':', p);
		if (p == std::string::npos) return order;
		std::string rest = printed.substr(p + 1);
		size_t e = rest.find('\n');
		if (e != std::string::npos) rest = rest.substr(0, e);
		size_t pos = 0;
		while (pos < rest.size())
		{
			size_t arrow = rest.find("->", pos);
			std::string tok = rest.substr(pos, arrow == std::string::npos ? std::string::npos : arrow - pos);
			size_t a = tok.find_first_not_of(" \t\r"), b = tok.find_last_not_of(" \t\r");
			if (a != std::string::npos) order.push_back(tok.substr(a, b - a + 1));
			if (arrow == std::string::npos) break;
			pos = arrow + 2;
		}
		return order;
	}
}

// ---------- the whole dashboard: 6 live panels + a note strip ----------
static void drawDashboard(Gfx& g, const Structures& s, const VizHighlight& h, float W, float H)
{
	using namespace viz;
	const float m = 8, noteH = 28;
	float pw = (W - 4 * m) / 3, ph = (H - noteH - 3 * m) / 2;
	Rc p[6];
	for (int i = 0; i < 6; i++)
	{
		p[i].x = m + (i % 3) * (pw + m);
		p[i].y = m + (i / 3) * (ph + m);
		p[i].w = pw; p[i].h = ph;
	}

	std::vector<TN> v;
	int rank = 0;
	flat(s.bst.root_, 0, v, rank);
	int bd = 0;
	for (size_t i = 0; i < v.size(); i++) bd = std::max(bd, v[i].depth + 1);
	panel(g, p[0], "BST", std::to_string(v.size()) + " nodes  |  depth " + std::to_string(bd), Col(80, 220, 150));
	drawTree(g, p[0], v, h);

	std::vector<TN> v2;
	rank = 0;
	flat(s.avl.root_, 0, v2, rank);
	panel(g, p[1], "AVL TREE", std::to_string(v2.size()) + " nodes  |  height " + std::to_string(s.avl.getHeight(s.avl.root_)), Col(90, 230, 190));
	drawTree(g, p[1], v2, h);

	panel(g, p[2], "MAX HEAP", std::to_string(s.heap.size_) + " pending  |  urgency", Col(255, 120, 90));
	drawHeap(g, p[2], s, h);

	panel(g, p[3], "GRAPH + BFS", "pump & field links", Col(90, 190, 255));
	drawGraph(g, p[3], s, h);

	panel(g, p[4], "HASH TABLE", std::to_string(s.table.size_) + " fields  |  " + std::to_string(s.table.capacity_) + " buckets", Col(255, 200, 80));
	drawHash(g, p[4], s, h);

	int qn = 0;
	for (ActionQueue::QNode* q = s.queue.front_; q != nullptr; q = q->next) qn++;
	panel(g, p[5], "QUEUE (FIFO)", std::to_string(qn) + " waiting", Col(200, 130, 255));
	drawQueue(g, p[5], s, h);

	std::string note = h.note.empty() ? "Ready. Use the buttons on the left - affected nodes get a gold ring." : h.note;
	g.text(m + 6, H - noteH / 2 - 2, note, 13, Col(205, 240, 220), false, 0);
	g.text(W - m - 6, H - noteH / 2 - 2, "colour = moisture (red dry ... blue wet)", 10, Col(150, 185, 172), false, 2);
}
#pragma once
