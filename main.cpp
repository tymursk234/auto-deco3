#include <Geode/Geode.hpp>
#include <Geode/modify/EditorPauseLayer.hpp>
#include <Geode/ui/Popup.hpp>
#include <algorithm>
#include <climits>
#include <cmath>
#include <random>
#include <set>
#include <sstream>

using namespace geode::prelude;

// ---------------------------------------------------------------------------
// Gotowe style: nazwa, tekstura przycisku, paleta kolorów (podgląd w oknie)
// ---------------------------------------------------------------------------
struct StylePreset {
	char const* name;
	char const* texture;
	ccColor3B pal[4];
};

static const StylePreset STYLES[] = {
	{"Neon", "GJ_button_02.png", {{0, 240, 255}, {255, 0, 200}, {20, 20, 60}, {255, 255, 255}}},
	{"Cyberpunk", "GJ_button_05.png", {{160, 0, 255}, {255, 40, 120}, {255, 220, 0}, {10, 10, 30}}},
	{"Ogien", "GJ_button_03.png", {{255, 60, 0}, {255, 160, 0}, {255, 230, 80}, {40, 0, 0}}},
	{"Lod", "GJ_button_02.png", {{120, 220, 255}, {200, 245, 255}, {40, 100, 200}, {10, 20, 60}}},
	{"Kosmos", "GJ_button_05.png", {{20, 0, 60}, {120, 60, 255}, {255, 255, 255}, {255, 150, 220}}},
	{"Natura", "GJ_button_01.png", {{40, 160, 60}, {120, 220, 90}, {120, 80, 40}, {200, 240, 255}}},
	{"Minimal", "GJ_button_04.png", {{240, 240, 240}, {160, 160, 160}, {60, 60, 60}, {0, 0, 0}}},
	{"Retro", "GJ_button_06.png", {{255, 200, 0}, {255, 80, 80}, {80, 200, 255}, {30, 30, 50}}},
};
static constexpr int STYLE_COUNT = sizeof(STYLES) / sizeof(STYLES[0]);

static char const* DENSITY_NAMES[] = {"Mala", "Srednia", "Duza"};
static int const DENSITY_COUNTS[] = {80, 160, 300};

static std::vector<int> parseIds(std::string const& s) {
	std::vector<int> out;
	std::stringstream ss(s);
	std::string tok;
	while (std::getline(ss, tok, ',')) {
		if (auto n = numFromString<int>(tok); n.isOk()) out.push_back(n.unwrap());
	}
	return out;
}

struct Deco {
	int id;
	float x, y, rot, sc; // x, y w jednostkach siatki
};

// ---------------------------------------------------------------------------
// Lokalny generator dekoracji (bez AI i bez internetu)
// ---------------------------------------------------------------------------
static std::vector<Deco> generate(
	int style, int target, std::vector<int> ids, int clearance, std::set<std::pair<int, int>> const& occ
) {
	if (ids.empty()) ids.push_back(1);

	int minX = INT_MAX, maxX = INT_MIN, maxY = 0;
	for (auto const& c : occ) {
		minX = std::min(minX, c.first);
		maxX = std::max(maxX, c.first);
		maxY = std::max(maxY, c.second);
	}
	if (occ.empty()) { minX = 0; maxX = 120; maxY = 6; }
	int width = maxX - minX + 1;

	// najwyższy obiekt w każdej kolumnie, wygładzony o +-2 kolumny
	std::vector<int> top(width, -1);
	for (auto const& c : occ) top[c.first - minX] = std::max(top[c.first - minX], c.second);
	std::vector<int> base(width);
	for (int i = 0; i < width; i++) {
		int t = -1;
		for (int d = -2; d <= 2; d++) {
			int j = i + d;
			if (j >= 0 && j < width) t = std::max(t, top[j]);
		}
		if (t < 0) t = maxY;
		base[i] = t + clearance;
	}
	auto B = [&](int x) { return base[std::clamp(x - minX, 0, width - 1)]; };

	std::mt19937 rng{std::random_device{}()};
	auto rnd = [&](int a, int b) { return std::uniform_int_distribution<int>(a, b)(rng); };
	auto rndf = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); };
	auto pick = [&]() { return ids[rnd(0, static_cast<int>(ids.size()) - 1)]; };

	std::vector<Deco> out;
	auto add = [&](int x, int y, float rot, float sc) {
		if (static_cast<int>(out.size()) >= target) return;
		if (x < minX || x > maxX || y < 0) return;
		if (occ.count({x, y})) return;
		out.push_back({pick(), x + 0.5f, y + 0.5f, rot, sc});
	};

	for (int a = 0; a < target * 8 && static_cast<int>(out.size()) < target; a++) {
		int x = rnd(minX, maxX);
		switch (style) {
			case 0: { // Neon: rytmiczny zygzak małych elementów
				x = minX + ((x - minX) / 3) * 3;
				add(x, B(x) + rnd(0, 1) * 2, 0.f, 0.6f);
			} break;
			case 1: { // Cyberpunk: słupy o różnej wysokości
				int h = rnd(1, 5);
				for (int k = 0; k < h; k++) add(x, B(x) + k, 0.f, 1.f);
			} break;
			case 2: { // Ogień: nieregularne języki nisko nad bazą
				add(x, B(x) + rnd(0, 2), rndf(-20.f, 20.f), rndf(0.5f, 1.3f));
			} break;
			case 3: { // Lód: zwisające sople
				int len = rnd(1, 3);
				for (int k = 0; k < len; k++) add(x, B(x) + 8 - k, 180.f, 0.8f);
			} break;
			case 4: { // Kosmos: gwiazdy i rzadkie planety
				if (rnd(0, 19) == 0) add(x, B(x) + rnd(2, 10), 0.f, rndf(1.8f, 2.6f));
				else add(x, B(x) + rnd(0, 12), rndf(0.f, 360.f), rndf(0.3f, 0.6f));
			} break;
			case 5: { // Natura: kępki trawy
				int n = rnd(2, 4);
				for (int k = 0; k < n; k++) add(x + k, B(x + k) + rnd(0, 1), rndf(-15.f, 15.f), rndf(0.5f, 1.f));
			} break;
			case 6: { // Minimal: rzadkie, symetryczne wzory
				x = minX + rnd(0, std::max(0, width / 8)) * 8;
				add(x, B(x) + 4, 0.f, 1.f);
				add(x, B(x) + 8, 0.f, 1.f);
				add(x + 4, B(x) + 6, 45.f, 1.f);
			} break;
			default: { // Retro: szachownica
				int y = B(x) + rnd(0, 3);
				if (((x + y) & 1) == 0) add(x, y, 0.f, 1.f);
			} break;
		}
	}
	return out;
}

// ---------------------------------------------------------------------------
// Okno dekoracji
// ---------------------------------------------------------------------------
class DecoPopup : public Popup {
protected:
	CCMenuItemSpriteExtra* m_densityBtn = nullptr;
	CCLabelBMFont* m_info = nullptr;
	CCLayerColor* m_swatch[4] = {};
	int m_style = 0;
	int m_density = 1;

	bool init() {
		if (!Popup::init(400.f, 240.f)) return false;
		this->setTitle("Auto Deco");

		// przyciski stylów, 2 rzędy po 4
		for (int i = 0; i < STYLE_COUNT; i++) {
			auto spr = ButtonSprite::create(STYLES[i].name, "bigFont.fnt", STYLES[i].texture, .55f);
			auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(DecoPopup::onStyle));
			btn->setTag(i);
			float x = 98.f * ((i % 4) - 1.5f);
			float y = (i < 4) ? 50.f : 16.f;
			m_buttonMenu->addChildAtPosition(btn, Anchor::Center, {x, y});
		}

		m_info = CCLabelBMFont::create("", "goldFont.fnt");
		m_info->setScale(.55f);
		m_mainLayer->addChildAtPosition(m_info, Anchor::Center, {-40.f, -20.f});

		for (int i = 0; i < 4; i++) {
			m_swatch[i] = CCLayerColor::create({255, 255, 255, 255}, 14.f, 14.f);
			m_mainLayer->addChildAtPosition(m_swatch[i], Anchor::Center, {95.f + i * 18.f, -27.f});
		}

		auto dSpr = ButtonSprite::create("", "bigFont.fnt", "GJ_button_04.png", .55f);
		m_densityBtn = CCMenuItemSpriteExtra::create(dSpr, this, menu_selector(DecoPopup::onDensity));
		m_buttonMenu->addChildAtPosition(m_densityBtn, Anchor::Center, {-80.f, -66.f});

		auto goSpr = ButtonSprite::create("Dekoruj!", "goldFont.fnt", "GJ_button_01.png", .8f);
		auto goBtn = CCMenuItemSpriteExtra::create(goSpr, this, menu_selector(DecoPopup::onGo));
		m_buttonMenu->addChildAtPosition(goBtn, Anchor::Center, {80.f, -66.f});

		auto hint = CCLabelBMFont::create("Zaznacz fragment poziomu, aby udekorowac tylko go", "chatFont.fnt");
		hint->setScale(.6f);
		hint->setOpacity(160);
		m_mainLayer->addChildAtPosition(hint, Anchor::Center, {0.f, -100.f});

		this->refresh();
		return true;
	}

	void refresh() {
		auto const& s = STYLES[m_style];
		m_info->setString(fmt::format("Styl: {}", s.name).c_str());
		for (int i = 0; i < 4; i++) m_swatch[i]->setColor(s.pal[i]);
		static_cast<ButtonSprite*>(m_densityBtn->getNormalImage())
			->setString(fmt::format("Gestosc: {}", DENSITY_NAMES[m_density]).c_str());
	}

	void onStyle(CCObject* sender) {
		m_style = static_cast<CCNode*>(sender)->getTag();
		this->refresh();
	}

	void onDensity(CCObject*) {
		m_density = (m_density + 1) % 3;
		this->refresh();
	}

	void onGo(CCObject*) {
		auto editor = LevelEditorLayer::get();
		if (!editor) return;

		// Zaznaczone obiekty, a jeśli brak - cały poziom.
		std::vector<GameObject*> objs;
		if (auto ui = EditorUI::get()) {
			if (auto sel = ui->getSelectedObjects()) {
				for (auto o : CCArrayExt<GameObject*>(sel)) objs.push_back(o);
			}
		}
		if (objs.empty()) {
			for (auto o : CCArrayExt<GameObject*>(editor->m_objects)) objs.push_back(o);
		}

		std::set<std::pair<int, int>> occ;
		for (auto o : objs) {
			occ.insert({
				static_cast<int>(std::floor(o->getPositionX() / 30.f)),
				static_cast<int>(std::floor(o->getPositionY() / 30.f))
			});
		}

		auto ids = parseIds(Mod::get()->getSettingValue<std::string>("allowed-ids"));
		int clearance = static_cast<int>(Mod::get()->getSettingValue<int64_t>("clearance"));
		int target = static_cast<int>(std::min<int64_t>(
			Mod::get()->getSettingValue<int64_t>("max-objects"), DENSITY_COUNTS[m_density]
		));

		auto decos = generate(m_style, target, ids, clearance, occ);

		int placed = 0;
		for (auto const& d : decos) {
			auto obj = editor->createObject(d.id, {d.x * 30.f, d.y * 30.f}, false);
			if (!obj) continue;
			obj->setRotation(d.rot);
			obj->setScale(d.sc);
			placed++;
		}
		Notification::create(fmt::format("Dodano {} obiektow", placed), NotificationIcon::Success)->show();
		this->onClose(nullptr);
	}

public:
	static DecoPopup* create() {
		auto ret = new DecoPopup();
		if (ret->init()) {
			ret->autorelease();
			return ret;
		}
		delete ret;
		return nullptr;
	}
};

// ---------------------------------------------------------------------------
// Przycisk w menu pauzy edytora
// ---------------------------------------------------------------------------
class $modify(AIDecoPause, EditorPauseLayer) {
	bool init(LevelEditorLayer* layer) {
		if (!EditorPauseLayer::init(layer)) return false;
		auto menu = CCMenu::create();
		auto spr = ButtonSprite::create("Auto Deco", "goldFont.fnt", "GJ_button_05.png", .8f);
		auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(AIDecoPause::onAIDeco));
		menu->addChild(btn);
		menu->setPosition({75.f, 40.f});
		this->addChild(menu);
		return true;
	}
	void onAIDeco(CCObject*) {
		if (auto p = DecoPopup::create()) p->show();
	}
};
