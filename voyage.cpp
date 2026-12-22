// Asciiverse: the voyage around Whales' trading game.
//
// Rogue Star (2013 to 2014) had a working market, a star map, a dock and a
// ship-to-ship battle that nothing ever started.  This file adds what the
// pitch promised ("think Star Control 2, but more roguelikelike"): pirates
// on the space lanes, uncharted worlds to land on and survey, the
// Precursor Vault at the end of a trail of fragments, the debt as the
// thing to beat, and saving.

#include "voyage.h"
#include "interface.h"
#include "globals.h"
#include "battle.h"
#include "window.h"
#include "rng.h"
#include "files.h"
#include "setup.h"
#include <cstdio>
#include <cstdlib>
#include <cstdarg>
#include <ctime>
#include <fstream>
#include <cmath>
#include <sstream>
#include <unistd.h>
#include <limits.h>
#include <sys/stat.h>
#ifdef __APPLE__
#include <mach-o/dyld.h>
#endif
#ifdef _WIN32
// Asciiverse: the one Windows call needed, declared here: <windows.h>
// defines `interface` and other names this code uses
#include <direct.h>
extern "C" __declspec(dllimport) unsigned long __stdcall
GetModuleFileNameA(void* module, char* name, unsigned long size);
#endif

Voyage VOY;

std::string random_name();

static std::string STATE_DIR = "save/";

static bool path_exists(const std::string& path)
{
  struct stat st;
  return stat(path.c_str(), &st) == 0;
}
static FILE* LOG = NULL;

// The bank's deadline: the debt must be gone by the end of the year 3004
static const int DEADLINE = 500;
// Past this the bank stops lending and takes the ship
static const int DEBT_LIMIT = 30000;

// ---------------------------------------------------------------- folders

static std::string exe_dir()
{
  char buf[PATH_MAX];
#if defined(_WIN32)
  unsigned long n = GetModuleFileNameA(NULL, buf, sizeof(buf));
  if (n == 0 || n >= sizeof(buf)) {
    return "";
  }
  std::string p(buf);
  for (size_t i = 0; i < p.size(); i++) {
    if (p[i] == '\\') {
      p[i] = '/';
    }
  }
#elif defined(__APPLE__)
  uint32_t size = sizeof(buf);
  if (_NSGetExecutablePath(buf, &size) != 0) {
    return "";
  }
  char real[PATH_MAX];
  if (!realpath(buf, real)) {
    return "";
  }
  std::string p(real);
#else
  ssize_t n = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
  if (n <= 0) {
    return "";
  }
  buf[n] = 0;
  std::string p(buf);
#endif
  size_t slash = p.rfind('/');
  return (slash == std::string::npos ? "" : p.substr(0, slash));
}

static void make_dirs(const std::string& path)
{
  for (size_t i = 1; i <= path.size(); i++) {
    if (i == path.size() || path[i] == '/') {
#ifdef _WIN32
      mkdir(path.substr(0, i).c_str());
#else
      mkdir(path.substr(0, i).c_str(), 0755);
#endif
    }
  }
}

// The screens (cuss/) are read beside the program, wherever it is started;
// the save, the scores and the log live in the player's own folder:
// $XDG_STATE_HOME/rogue-star (usually ~/.local/state/rogue-star), or
// ~/Library/Application Support/rogue-star on macOS.
void voyage_set_directories()
{
  std::string dir = exe_dir();
  if (!dir.empty() && path_exists(dir + "/cuss")) {
    if (chdir(dir.c_str()) != 0) {
      return;
    }
  }
  const char* home = getenv("HOME");
  std::string state;
#if defined(_WIN32)
  const char* appdata = getenv("APPDATA");
  if (appdata && *appdata) {
    state = std::string(appdata) + "/rogue-star";
  }
#elif defined(__APPLE__)
  if (home) {
    state = std::string(home) + "/Library/Application Support/rogue-star";
  }
#else
  const char* xdg = getenv("XDG_STATE_HOME");
  if (xdg && *xdg) {
    state = std::string(xdg) + "/rogue-star";
  } else if (home) {
    state = std::string(home) + "/.local/state/rogue-star";
  }
#endif
  if (!state.empty()) {
    make_dirs(state);
    STATE_DIR = state + "/";
  } else {
    make_dirs("save");
  }
  const char* logvar = getenv("ROGUESTAR_LOG");
  if (logvar && *logvar) {
    LOG = fopen((STATE_DIR + "rogue-star.log").c_str(), "a");
  }
}

void voyage_log(const char* fmt, ...)
{
  if (!LOG) {
    return;
  }
  va_list ap;
  va_start(ap, fmt);
  fprintf(LOG, "day %d: ", WORLD.day);
  vfprintf(LOG, fmt, ap);
  va_end(ap);
  fputc('\n', LOG);
  fflush(LOG);
}

static std::string save_path()  { return STATE_DIR + "voyage.sav"; }
static std::string score_path() { return STATE_DIR + "scores.txt"; }

bool voyage_has_save()
{
  return path_exists(save_path());
}

// ---------------------------------------------------------------- the galaxy

static bool planet_spot_free(int x, int y)
{
  for (int i = 0; i < PLANETS.size(); i++) {
    if (abs(PLANETS[i].posx - x) <= 1 && abs(PLANETS[i].posy - y) <= 1) {
      return false;
    }
  }
  return true;
}

static void add_uncharted(int find, int xmin, int xmax, std::string name,
                          long sym, nc_color col)
{
  Planet tmp;
  tmp.randomize();
  for (int tries = 0; tries < 500; tries++) {
    int x = rng(xmin, xmax), y = rng(0, 17);
    if (planet_spot_free(x, y)) {
      tmp.posx = x;
      tmp.posy = y;
      break;
    }
  }
  tmp.uid = PLANETS.size();
  tmp.uncharted = true;
  tmp.find = find;
  tmp.name = name.empty() ? tmp.name + "?" : name;
  tmp.sym = glyph(sym, col, c_black);
  PLANETS.push_back(tmp);
}

// The charted worlds, then four uncharted ones: three hold a fragment of a
// Precursor star chart, one holds nothing but trouble.  Same seed, same
// galaxy, so a save only needs the seed.
static void build_galaxy(int seed)
{
  srand(seed);
  PLANETS.clear();
  init_planets();
  for (int i = 0; i < 4; i++) {
    add_uncharted(i < 3 ? 1 : 0, 0, 35, "", '?', c_magenta);
  }
  // ROGUESTAR_SEED makes a whole voyage repeatable (testing, the preview)
  const char* fixed = getenv("ROGUESTAR_SEED");
  srand(fixed && *fixed ? seed + 1 : time(NULL));
}

static void reveal_vault()
{
  int seed_state = rand();
  srand(VOY.seed + 7);
  add_uncharted(2, 26, 35, "The Vault", '*', c_yellow);
  srand(seed_state);
  VOY.vault_revealed = true;
}

void voyage_new()
{
  VOY = Voyage();
  VOY.seed = time(NULL) & 0xffffff;
  const char* fixed = getenv("ROGUESTAR_SEED");
  if (fixed && *fixed) {
    VOY.seed = atoi(fixed);
  }
  build_galaxy(VOY.seed);
  WORLD = World();
  PLR = Ship();
  PLR.init();
  voyage_log("new voyage, seed %d", VOY.seed);
}

// ---------------------------------------------------------------- saving

static int part_index(Ship_part_type* t)
{
  for (int i = 0; i < PARTS.size(); i++) {
    if (PARTS[i] == t) {
      return i;
    }
  }
  return 0;
}

void voyage_save()
{
  std::ofstream out(save_path().c_str());
  out << "rogue-star-save 3\n";
  out << VOY.seed << " " << WORLD.day << " " << VOY.fragments << " "
      << (VOY.vault_revealed ? 1 : 0) << " " << (VOY.debt_cleared ? 1 : 0)
      << " " << VOY.battles_won << " " << VOY.finds_value << "\n";
  for (int i = 0; i < PLANETS.size(); i++) {
    out << (PLANETS[i].surveyed ? 1 : 0) << " ";
  }
  out << "\n";
  out << PLR.posx << " " << PLR.posy << " " << PLR.cash << " " << PLR.debt
      << " " << PLR.rep_trader << " " << PLR.rep_combat << " "
      << PLR.rep_criminal << " " << PLR.trade_volume << " "
      << PLR.rep_trade_accel << " " << PLR.crew_amount << " "
      << PLR.crew_morale << "\n";
  out << PLR.parts.size() << "\n";
  for (int i = 0; i < PLR.parts.size(); i++) {
    out << part_index(PLR.parts[i].type) << " " << PLR.parts[i].hp << " "
        << PLR.parts[i].charge << " " << PLR.parts[i].emp << "\n";
  }
  for (int i = 0; i < NUM_GOODS; i++) {
    out << PLR.cargo.amount[i] << " " << PLR.cargo.price[i] << " ";
  }
  out << "\n" << WORLD.news.size() << "\n";
  for (int i = 0; i < WORLD.news.size(); i++) {
    out << WORLD.news[i].start << " " << WORLD.news[i].end << " "
        << WORLD.news[i].text << "\n";
  }
  for (int i = 0; i < NUM_GOODS; i++) {
    out << WORLD.price_adjustment[i] << " ";
  }
  out << "\n";
  // version 2: the law
  out << VOY.arrests << " " << VOY.raids << " " << (VOY.port_checked ? 1 : 0)
      << " " << (VOY.port_closed ? 1 : 0) << "\n";
  // version 3: the events still moving prices, so the market picks up where
  // it was (the news text alone used to come back, without its effect)
  out << WORLD.current_events.size() << "\n";
  for (int i = 0; i < WORLD.current_events.size(); i++) {
    Event& ev = WORLD.current_events[i];
    out << ev.modifiers.size();
    for (int n = 0; n < ev.modifiers.size(); n++) {
      Price_modifier& m = ev.modifiers[n];
      out << " " << int(m.good) << " " << m.planet_id << " "
          << m.static_change << " " << m.percent_change << " "
          << m.supply_change << " " << m.demand_change << " " << m.timeout;
    }
    out << "\n";
  }
}

bool voyage_load()
{
  std::ifstream in(save_path().c_str());
  std::string tag;
  int version, vault, cleared;
  if (!(in >> tag >> version) || tag != "rogue-star-save" || version < 1 ||
      version > 3) {
    return false;
  }
  VOY = Voyage();
  in >> VOY.seed >> WORLD.day >> VOY.fragments >> vault >> cleared
     >> VOY.battles_won >> VOY.finds_value;
  int day = WORLD.day;
  build_galaxy(VOY.seed);
  WORLD = World();
  WORLD.day = day;
  VOY.debt_cleared = (cleared != 0);
  if (vault) {
    reveal_vault();
  }
  for (int i = 0; i < PLANETS.size(); i++) {
    int s;
    in >> s;
    PLANETS[i].surveyed = (s != 0);
  }
  PLR = Ship();
  in >> PLR.posx >> PLR.posy >> PLR.cash >> PLR.debt >> PLR.rep_trader
     >> PLR.rep_combat >> PLR.rep_criminal >> PLR.trade_volume
     >> PLR.rep_trade_accel >> PLR.crew_amount >> PLR.crew_morale;
  int n;
  in >> n;
  for (int i = 0; i < n; i++) {
    int idx, hp, charge, emp;
    in >> idx >> hp >> charge >> emp;
    if (idx <= 0 || idx >= PARTS.size()) {
      continue;
    }
    Ship_part part(PARTS[idx]);
    part.hp = hp;
    part.charge = charge;
    part.emp = emp;
    PLR.add_part(part);
  }
  for (int i = 0; i < NUM_GOODS; i++) {
    in >> PLR.cargo.amount[i] >> PLR.cargo.price[i];
  }
  in >> n;
  std::string rest;
  std::getline(in, rest);
  for (int i = 0; i < n; i++) {
    News_item item;
    in >> item.start >> item.end;
    std::getline(in, item.text);
    if (!item.text.empty() && item.text[0] == ' ') {
      item.text = item.text.substr(1);
    }
    WORLD.news.push_back(item);
  }
  for (int i = 0; i < NUM_GOODS; i++) {
    in >> WORLD.price_adjustment[i];
  }
  if (version >= 2) {
    int checked, closed;
    in >> VOY.arrests >> VOY.raids >> checked >> closed;
    VOY.port_checked = (checked != 0);
    VOY.port_closed = (closed != 0);
  }
  if (version >= 3) {
    int events;
    in >> events;
    for (int i = 0; i < events && in.good(); i++) {
      Event ev("saved", "", 0, c_white, 0);
      int mods;
      in >> mods;
      for (int n = 0; n < mods && in.good(); n++) {
        Price_modifier m;
        int good;
        in >> good >> m.planet_id >> m.static_change >> m.percent_change
           >> m.supply_change >> m.demand_change >> m.timeout;
        if (good <= 0 || good >= NUM_GOODS || m.planet_id < -1 ||
            m.planet_id >= int(PLANETS.size())) {
          continue;
        }
        m.good = Good_id(good);
        ev.modifiers.push_back(m);
      }
      if (!ev.modifiers.empty()) {
        WORLD.current_events.push_back(ev);
      }
    }
  }
  voyage_log("loaded (save version %d)", version);
  return !in.fail();
}

void voyage_forget_save()
{
  unlink(save_path().c_str());
}

// ---------------------------------------------------------------- scores

static void add_score(const std::string& how)
{
  std::ofstream out(score_path().c_str(), std::ios::app);
  int worth = PLR.cash - PLR.debt + VOY.finds_value;
  out << worth << " " << WORLD.day << " " << how << "\n";
}

std::string voyage_best_score()
{
  std::ifstream in(score_path().c_str());
  int worth, day, best = -1000000000, runs = 0;
  std::string how, best_how;
  while (in >> worth >> day) {
    std::getline(in, how);
    runs++;
    if (worth > best) {
      best = worth;
      best_how = how;
    }
  }
  if (runs == 0) {
    return "";
  }
  std::stringstream ss;
  ss << "Best voyage: worth " << best << " credits," << best_how;
  return ss.str();
}

// ---------------------------------------------------------------- endings

static void ending(const std::string& title, nc_color col,
                   const std::string& text, const std::string& how)
{
  Window w(0, 0, 80, 24);
  w.clear();
  w.putstr(6, 3, col, c_black, title);
  std::vector<std::string> lines;
  std::string line;
  std::stringstream ss(text);
  while (std::getline(ss, line)) {
    lines.push_back(line);
  }
  for (int i = 0; i < lines.size(); i++) {
    w.putstr(6, 5 + i, c_ltgray, c_black, lines[i]);
  }
  std::stringstream st;
  st << WORLD.get_date_str() << ".  Cash " << PLR.cash << ", debt "
     << PLR.debt << ", battles won " << VOY.battles_won << ", fragments "
     << VOY.fragments << " of 3.";
  w.putstr(6, 15, c_white, c_black, st.str());
  w.putstr(6, 18, c_dkgray, c_black, "Press Space.");
  w.refresh();
  add_score(how);
  voyage_log("ending: %s", how.c_str());
  while (getch() != ' ');
}

// Called on the main screen each time round; true when the game is over
bool voyage_check_end()
{
  if (!VOY.debt_cleared && PLR.debt <= 0) {
    VOY.debt_cleared = true;
    ending("THE VINDICATOR IS YOURS.", c_ltgreen,
"The last payment clears.  The bank's man shakes your hand like it hurts\n"
"him, and the Vindicator is yours, every bolt of her.\n"
"\n"
"You can keep flying: there are still worlds nobody has charted, and the\n"
"Precursors left more behind than anyone knows.", " the debt paid");
    return false;  // they may fly on as a free trader
  }
  if (PLR.debt >= DEBT_LIMIT) {
    ending("REPOSSESSED.", c_ltred,
"The debt has passed what any bank will carry.  Collectors meet you at the\n"
"dock with papers and a tow, and the Vindicator flies on without you.", " repossessed");
    voyage_forget_save();
    return true;
  }
  if (!VOY.debt_cleared && WORLD.day > DEADLINE) {
    ending("THE BANK'S PATIENCE ENDS.", c_ltred,
"The end of the year 3004 comes and the debt is still there.  The bank\n"
"takes the Vindicator back.", " out of time");
    voyage_forget_save();
    return true;
  }
  if (PLR.crew_amount <= 0) {
    ending("LOST IN THE BLACK.", c_ltred,
"There is nobody left aboard to fly her.  The Vindicator drifts on, a\n"
"cold hull for the next salvage crew to find.", " crew lost");
    voyage_forget_save();
    return true;
  }
  // Stranded: on a world with no dock and not enough fuel to leave it
  Planet* here = planet_at(PLR.posx, PLR.posy);
  if (here && here->uncharted) {
    bool can_leave = false;
    for (int i = 0; i < PLANETS.size(); i++) {
      if (PLANETS[i].uncharted) {
        continue;
      }
      int dx = PLR.posx - PLANETS[i].posx, dy = PLR.posy - PLANETS[i].posy;
      int dist = int(sqrt(double(dx * dx + dy * dy)));
      if (PLR.travel_cost(dist) <= PLR.fuel_remaining()) {
        can_leave = true;
      }
    }
    if (!can_leave) {
      ending("STRANDED.", c_ltred,
"The tanks are dry and there is no dock for parsecs.  You light a beacon\n"
"and wait.  Nobody comes.", " stranded");
      voyage_forget_save();
      return true;
    }
  }
  return false;
}

// ---------------------------------------------------------------- the law
//
// Whales gave the ship a criminal reputation and wrote down what it should
// mean (the ship screen's help): police and bounty hunters hunt you more
// and more persistently, you risk capture at public docks, and pirates who
// are usually foes may treat you as one of their own.  Nothing raised it.
// Now raiding merchants, running from or fighting the police raise it; it
// fades slowly, and paying a fine cuts it to a third.  The left half of
// the map (the core worlds) is patrolled; the frontier mostly is not.

static bool core_world(int index)
{
  return index >= 0 && index < PLANETS.size() && !PLANETS[index].uncharted &&
         PLANETS[index].posx < 18;
}

static void add_criminal(int amount, const char* why)
{
  PLR.rep_criminal += amount;
  if (PLR.rep_criminal > 200) {
    PLR.rep_criminal = 200;
  }
  if (PLR.rep_criminal < 0) {
    PLR.rep_criminal = 0;
  }
  voyage_log("criminal %+d (%s), now %d", amount, why, PLR.rep_criminal);
}

std::string voyage_record_name()
{
  if (PLR.rep_criminal <= 0) {
    return "<c=ltgreen>clean<c=/>";
  }
  if (PLR.rep_criminal < 30) {
    return "<c=yellow>known<c=/>";
  }
  if (PLR.rep_criminal < 80) {
    return "<c=ltred>wanted<c=/>";
  }
  return "<c=red>most wanted<c=/>";
}

static int fine_amount()
{
  return 300 + PLR.rep_criminal * 40;
}

static void name_ship(Ship& s, const char* const* names, const char* prefix)
{
  int n = 0;
  while (names[n]) {
    n++;
  }
  s.name = std::string(prefix) + names[rng(0, n - 1)];
}

static const char* PATROL_NAMES[] = {
  "Vigil", "Steadfast", "Warden", "Tally", "Due Process", "Lantern",
  "Plumb Line", "Fair Weather", NULL
};
static const char* HUNTER_NAMES[] = {
  "Long Odds", "Collector", "Paper Moon", "Quiet Debt", "Ninth Hour",
  "Small Mercy", NULL
};
static const char* MERCHANT_NAMES[] = {
  "Patient Mule", "Good Margin", "Ore Wagon", "Slow Harvest", "Ledger Maid",
  "Bulk Rate", "Honest Weight", NULL
};

// Patrol cutters disable before they destroy: an ion cannon and a laser,
// and a hydrogen drive that is hard to outrun
static Ship make_patrol()
{
  Ship p;
  name_ship(p, PATROL_NAMES, "Cutter ");
  p.add_part(SP_ENGINE_HYDROGEN);
  p.add_part(SP_ION);
  p.add_part(SP_LASER);
  p.add_part(SP_PLATING);
  p.add_part(WORLD.day > 200 ? SP_DEFLECTOR : SP_SHIELD);
  p.crew_amount = rng(14, 20) + WORLD.day / 40;
  return p;
}

static Ship make_hunter()
{
  Ship p;
  name_ship(p, HUNTER_NAMES, "");
  p.add_part(PLR.rep_criminal >= 120 ? SP_ENGINE_FUSION : SP_ENGINE_HYDROGEN);
  p.add_part(SP_MISSILES);
  p.add_part(SP_MASS_DRIVER);
  if (PLR.rep_criminal >= 100) {
    p.add_part(SP_ION);
  }
  p.add_part(SP_HEAVY_PLATING);
  p.add_part(SP_DEFLECTOR);
  p.add_part(SP_ECM);
  p.crew_amount = rng(14, 20) + WORLD.day / 40;
  return p;
}

static Ship make_merchant()
{
  Ship p;
  name_ship(p, MERCHANT_NAMES, "");
  p.add_part(SP_ENGINE);
  p.add_part(SP_CARGO_BAY);  // heavy with cargo, and slow for it
  p.add_part(SP_CARGO_BAY);
  p.add_part(SP_CARGO_BAY);
  p.add_part(SP_PLATING);
  p.add_part(SP_MASS_DRIVER);
  p.crew_amount = rng(8, 12);
  return p;
}

// Taken in: a fine (doubled after a fight), days in the cells, and the
// record cut to a third.  What you can't pay goes on the bank's debt.
static void arrest(bool fought)
{
  int fine = fine_amount() * (fought ? 2 : 1);
  int days = (fought ? 10 : 4);
  VOY.arrests++;
  std::stringstream ss;
  ss << "<c=ltred>ARRESTED.<c=/>\n\nThe Vindicator is boarded and impounded.  "
     << days << " days in the cells, and a fine of <c=yellow>" << fine
     << "<c=/> credits.";
  if (PLR.cash >= fine) {
    PLR.cash -= fine;
    ss << "\n\nYou pay it.";
  } else {
    int owed = fine - PLR.cash;
    PLR.cash = 0;
    PLR.debt += owed;
    ss << "\n\nYou can't pay it all: the court sends the bank a bill for "
       << owed << ", and the bank adds it to your debt.";
  }
  ss << "\n\nYour record is cleaner for it.";
  WORLD.advance_days(days);
  add_criminal(-(PLR.rep_criminal * 2) / 3, "arrested");
  voyage_log("arrested, fine %d, days %d", fine, days);
  popup_scrollable("%s", ss.str().c_str());
}

static int fight(Ship enemy, bool can_surrender, int wingmen = 0,
                 Ship wing = Ship(), bool runs = false)
{
  Battle battle;
  battle.can_surrender = can_surrender;
  battle.add_enemy(enemy);
  battle.enemies[0].runs = runs;
  for (int i = 0; i < wingmen; i++) {
    wing.name += (i == 0 ? " II" : " III");
    battle.add_enemy(wing);
  }
  battle.init();
  int result = battle.main_loop();
  voyage_log("battle with %s: %d, crew %d", enemy.name.c_str(), result,
             PLR.crew_amount);
  return result;
}

static void salvage(const std::string& name, int extra)
{
  int amount = rng(800, 2400) + WORLD.day * 5 + extra;
  PLR.cash += amount;
  PLR.rep_combat += 10;
  VOY.battles_won++;
  popup("<c=ltgreen>Victory!<c=/>  You board the %s and strip it: %d credits "
        "in salvage.", name.c_str(), amount);
}

// A fight with the police or a hunter, and what follows from how it ends
static void lawful_fight(Ship enemy, int wingmen, bool police)
{
  if (police) {
    add_criminal(25, "fired on the police");
  }
  int result = fight(enemy, true, wingmen, enemy);
  if (result == 1) {
    if (police) {
      add_criminal(20, "beat a patrol");
    }
    salvage(enemy.name, police ? 0 : 1500);
  } else if (result == 0) {
    popup("You got away.");
  } else if (result == -2) {
    arrest(true);
  }
}

// A patrol stops you
static void police_stop(bool frontier)
{
  Ship cutter = make_patrol();
  int fine = fine_amount();
  voyage_log("patrol stop: %s, record %d", cutter.name.c_str(),
             PLR.rep_criminal);
  long ch = popup_getkey(
"<c=ltblue>PATROL<c=/>\n\n"
"The <c=ltblue>%s<c=/> runs up alongside: \"Vindicator, heave to and\n"
"prepare to be boarded.\"  Your record: %s.  The fine stands at\n"
"<c=yellow>%d<c=/> credits.\n\n"
"<c=magenta>S<c=/>ubmit and pay   <c=magenta>B<c=/>ribe (%d)   "
"<c=magenta>R<c=/>un for it   <c=magenta>F<c=/>ight",
    cutter.name.c_str(), voyage_record_name().c_str(), fine, fine / 3);
  if (ch == 'b' || ch == 'B') {
    int bribe = fine / 3;
    int chance = (frontier ? 70 : 40);
    if (PLR.cash >= bribe && rng(1, 100) <= chance) {
      PLR.cash -= bribe;
      voyage_log("bribe %d taken", bribe);
      popup("The captain pockets %d credits and finds nothing worth "
            "boarding for.", bribe);
      return;
    }
    add_criminal(10, "offered a bribe");
    ch = popup_getkey(
"The captain is not for sale, and now it's on the record.\n\n"
"<c=magenta>S<c=/>ubmit   <c=magenta>F<c=/>ight");
    if (ch != 'f' && ch != 'F') {
      ch = 's';
    }
  }
  if (ch == 'r' || ch == 'R') {
    int escape = 30 + PLR.evasion() / 2 - cutter.evasion() / 4;
    if (rng(1, 100) <= escape) {
      add_criminal(5, "ran from a patrol");
      popup("You burn for open space and lose the %s in a gas cloud.",
            cutter.name.c_str());
      return;
    }
    add_criminal(5, "ran from a patrol");
    popup("The %s's drive is faster.  Its ion cannon comes about.",
          cutter.name.c_str());
    // a cutter fires first on a runner, but it isn't firing on the police
    int result = fight(cutter, true);
    if (result == 1) {
      add_criminal(20, "beat a patrol");
      salvage(cutter.name, 0);
    } else if (result == 0) {
      popup("You got away.");
    } else if (result == -2) {
      arrest(true);
    }
    return;
  }
  if (ch == 'f' || ch == 'F') {
    lawful_fight(cutter, PLR.rep_criminal >= 100 ? 1 : 0, true);
    return;
  }
  // Submit
  if (PLR.cash >= fine) {
    PLR.cash -= fine;
    add_criminal(-(PLR.rep_criminal * 2) / 3, "paid a fine");
    voyage_log("fine paid %d", fine);
    popup("The boarding party goes through the ship.  You pay %d credits and "
          "your record is cleaner for it.", fine);
  } else {
    arrest(false);
  }
}

// A bounty hunter with your name on a warrant
static void hunter_attack()
{
  Ship hunter = make_hunter();
  int wing = (PLR.rep_combat >= 60 && PLR.rep_criminal >= 100 ? 1 : 0);
  voyage_log("bounty hunter: %s, record %d", hunter.name.c_str(),
             PLR.rep_criminal);
  long ch = popup_getkey(
"<c=red>BOUNTY HUNTER<c=/>\n\n"
"The <c=yellow>%s<c=/> has a warrant with the Vindicator's name on it,\n"
"%s.  Its captain would rather bring you in alive.\n\n"
"<c=magenta>S<c=/>urrender   <c=magenta>R<c=/>un for it   "
"<c=magenta>F<c=/>ight",
    hunter.name.c_str(),
    (wing ? "and has brought a friend" : "and the bounty is good"));
  if (ch == 's' || ch == 'S') {
    arrest(false);
    return;
  }
  if (ch == 'r' || ch == 'R') {
    int escape = 25 + PLR.evasion() / 2 - hunter.evasion() / 4;
    if (rng(1, 100) <= escape) {
      popup("You give the %s the slip.", hunter.name.c_str());
      return;
    }
    popup("The %s stays on your tail.  You'll have to fight!",
          hunter.name.c_str());
  }
  lawful_fight(hunter, wing, false);
}

// A merchant on the lane: let it pass, or turn pirate
static void merchant_meeting(bool core)
{
  Ship merchant = make_merchant();
  long ch = popup_getkey(
"<c=ltgray>A FREIGHTER<c=/>\n\n"
"The merchant ship <c=white>%s<c=/> crosses your path, low in the water\n"
"with cargo and lightly armed.  It will run.%s\n\n"
"<c=magenta>A<c=/>ttack it   <c=magenta>Enter<c=/> let it pass",
    merchant.name.c_str(),
    (PLR.rep_criminal >= 40 ? "  It knows your ship." : ""));
  if (ch != 'a' && ch != 'A') {
    return;
  }
  VOY.raids++;
  add_criminal(core ? 20 : 12, "raided a merchant");
  int result = fight(merchant, false, 0, Ship(), true);
  if (result == 1) {
    std::stringstream ss;
    int cash = rng(200, 1200);
    PLR.cash += cash;
    PLR.rep_combat += 5;
    VOY.battles_won++;
    ss << "<c=ltred>You take the " << merchant.name << ".<c=/>\n\n"
       << cash << " credits from its strongbox";
    Good_id good = Good_id(rng(1, NUM_GOODS - 1));
    int room = PLR.cargo_remaining() / GOOD_DATA[good]->volume;
    int amount = rng(5, 20);
    if (amount > room) {
      amount = room;
    }
    if (amount > 0) {
      PLR.cargo.add_good(good, amount, 0);
      ss << ", and " << amount << " " << GOOD_DATA[good]->name
         << " into your hold";
    }
    ss << ".";
    voyage_log("raid on %s: %d credits, %d of good %d", merchant.name.c_str(),
               cash, amount, int(good));
    popup_scrollable("%s", ss.str().c_str());
    // In the core somebody always calls it in
    if (core && rng(1, 100) <= 40) {
      popup("<c=ltblue>A patrol answers the freighter's distress call.<c=/>");
      police_stop(false);
    }
  } else if (result == 0) {
    popup("The %s gets away, and it will tell the police all about you.",
          merchant.name.c_str());
  }
  // A lost raid ends the voyage on the main screen (no crew left)
}

// The port police at a core world's dock and market
bool voyage_port_check()
{
  Planet* here = planet_at(PLR.posx, PLR.posy);
  if (!here || here->uncharted) {
    return true;
  }
  if (VOY.port_closed) {
    // With too little fuel to reach another dock there is no choice
    bool can_leave = false;
    for (int i = 0; i < PLANETS.size(); i++) {
      if (PLANETS[i].uncharted || &PLANETS[i] == here) {
        continue;
      }
      int dx = PLR.posx - PLANETS[i].posx, dy = PLR.posy - PLANETS[i].posy;
      int dist = int(sqrt(double(dx * dx + dy * dy)));
      if (PLR.travel_cost(dist) <= PLR.fuel_remaining()) {
        can_leave = true;
      }
    }
    if (!can_leave) {
      popup("Your tanks are too low to reach another dock.  There is nothing "
            "for it but to walk into the port office on %s.",
            here->name.c_str());
      VOY.port_closed = false;
      arrest(false);
      return true;
    }
    popup("The port police are watching your berth.  Better not show your "
          "face on %s again this visit.", here->name.c_str());
    return false;
  }
  if (VOY.port_checked || here->posx >= 18 || PLR.rep_criminal < 30) {
    return true;
  }
  VOY.port_checked = true;
  int chance = (PLR.rep_criminal - 20) / 2;
  if (chance > 60) {
    chance = 60;
  }
  if (rng(1, 100) > chance) {
    return true;
  }
  voyage_log("port police on %s", here->name.c_str());
  long ch = popup_getkey(
"<c=ltblue>PORT POLICE<c=/>\n\n"
"An officer at the dock on %s looks at the Vindicator's papers, then at\n"
"you, then reaches for a radio.  Your record: %s.\n\n"
"<c=magenta>S<c=/>urrender   <c=magenta>C<c=/>ast off before they board",
    here->name.c_str(), voyage_record_name().c_str());
  if (ch == 's' || ch == 'S') {
    arrest(false);
    return true;
  }
  VOY.port_closed = true;
  add_criminal(5, "slipped the port police");
  popup("You cast off with the cargo hatch still open.  No dock and no "
        "market for you on %s this visit.", here->name.c_str());
  return false;
}

// ---------------------------------------------------------------- pirates

static const char* PIRATE_NAMES[] = {
  "Black Comet", "Gutter Saint", "Red Ledger", "Widow's Wake", "Hungry Dark",
  "Last Laugh", "Rust Baron", "Cold Fortune", NULL
};

static Ship make_pirate()
{
  Ship p;
  int n = 0;
  while (PIRATE_NAMES[n]) {
    n++;
  }
  p.name = PIRATE_NAMES[rng(0, n - 1)];
  p.add_part(SP_ENGINE);
  // Asciiverse: pirates arm with what they can get; the later in the
  // voyage, the better the guns
  switch (rng(0, WORLD.day > 120 ? 3 : 1)) {
    case 0: p.add_part(SP_MASS_DRIVER); break;
    case 1: p.add_part(SP_PLASMA);      break;
    case 2: p.add_part(SP_LASER);       break;
    case 3: p.add_part(SP_MISSILES);    break;
  }
  if (WORLD.day > 60 || one_in(2)) {
    p.add_part(SP_PLATING);
  }
  if (WORLD.day > 150 && one_in(2)) {
    p.add_part(SP_SHIELD);
  }
  if (WORLD.day > 200 && one_in(3)) {
    p.add_part(one_in(2) ? SP_PLASMA : SP_MASS_DRIVER);
  }
  if (WORLD.day > 250 && one_in(4)) {
    p.add_part(SP_ECM);
  }
  p.crew_amount = rng(8, 14) + WORLD.day / 30;
  return p;
}

void voyage_after_travel(int dest)
{
  if (dest < 0 || dest >= PLANETS.size()) {
    return;
  }
  VOY.port_checked = false;
  VOY.port_closed = false;
  bool core = core_world(dest);
  int crim = PLR.rep_criminal;

  // Asciiverse: one meeting a trip at most: bounty hunters, then the
  // police, then a merchant, then pirates.  ROGUESTAR_ENCOUNTER forces one
  // (hunter, patrol, merchant, pirates) for testing.
  const char* forced = getenv("ROGUESTAR_ENCOUNTER");
  std::string force_enc = (forced ? forced : "");

  int hunter_chance = (crim >= 60 ? (crim - 40) / 4 : 0);
  if (hunter_chance > 35) {
    hunter_chance = 35;
  }
  if (force_enc == "hunter" ||
      (force_enc.empty() && rng(1, 100) <= hunter_chance)) {
    hunter_attack();
    return;
  }

  // Patrols keep the core lanes; on the frontier they come out only for
  // the wanted
  int patrol_chance = 0;
  if (core) {
    patrol_chance = (crim > 0 ? 25 + crim / 2 : 0);
  } else if (crim >= 30) {
    patrol_chance = crim / 8;
  }
  if (patrol_chance > 85) {
    patrol_chance = 85;
  }
  if (force_enc == "patrol" ||
      (force_enc.empty() && rng(1, 100) <= patrol_chance)) {
    police_stop(!core);
    return;
  }

  if (force_enc == "merchant" ||
      (force_enc.empty() && rng(1, 100) <= 10)) {
    merchant_meeting(core);
    return;
  }

  // Out past the core worlds (the right half of the map) the lanes are
  // lawless; the left half is patrolled.
  int chance = 10;
  if (PLANETS[dest].posx >= 18) {
    chance += 15;
  }
  if (PLANETS[dest].uncharted) {
    chance += 10;
  }
  chance += PLR.cash / 4000;  // fat purses draw attention
  chance -= PLR.rep_combat / 20;  // and a deadly name keeps them off
  if (chance < 3) {
    chance = 3;
  }
  const char* force = getenv("ROGUESTAR_PIRATES");  // for testing: 0 to 100
  if (force && *force) {
    chance = atoi(force);
  }
  if (force_enc == "pirates") {
    chance = 100;
  }
  voyage_log("arrived at %s, pirate chance %d", PLANETS[dest].name.c_str(),
             chance);
  if (!force_enc.empty() && force_enc != "pirates") {
    return;
  }
  if (rng(1, 100) > chance) {
    return;
  }
  Ship pirate = make_pirate();
  voyage_log("pirates: %s", pirate.name.c_str());
  // Pirates who know your name may count you as one of their own
  int friendly = crim / 2;
  if (friendly > 70) {
    friendly = 70;
  }
  if (crim >= 40 && rng(1, 100) <= friendly) {
    voyage_log("pirates waved us through");
    popup("The <c=yellow>%s<c=/> drops out of the dark, reads your "
          "transponder and dips its guns.  \"No toll for one of us, "
          "Vindicator.  Good hunting.\"", pirate.name.c_str());
    return;
  }
  int toll = PLR.cash / 5;
  if (toll < 300) {
    toll = 300;
  }
  long ch = popup_getkey(
"<c=ltred>PIRATES!<c=/>\n\n"
"The <c=yellow>%s<c=/> drops out of the dark across your bow.  Its captain\n"
"wants <c=yellow>%d<c=/> credits to let you pass.\n\n"
"<c=magenta>F<c=/>ight   <c=magenta>R<c=/>un for it   <c=magenta>P<c=/>ay the toll"
"%s",
    pirate.name.c_str(), toll,
    (core ? "   <c=magenta>C<c=/>all the patrol" : ""));
  if (core && (ch == 'c' || ch == 'C')) {
    // The patrol comes if it can, and looks at you too
    if (rng(1, 100) <= 60) {
      voyage_log("called the patrol: it came");
      if (PLR.rep_criminal >= 30) {
        popup("A patrol cutter answers and the %s runs for the dark.  Then "
              "the cutter turns its attention to you.", pirate.name.c_str());
        police_stop(false);
      } else {
        popup("A patrol cutter answers your call, and the %s runs for the "
              "dark rather than face it.", pirate.name.c_str());
      }
      return;
    }
    voyage_log("called the patrol: nobody came");
    popup("Nobody answers.  The %s's captain laughs over the channel: "
          "\"Fight or pay, Vindicator.\"", pirate.name.c_str());
    ch = popup_getkey("<c=magenta>F<c=/>ight   <c=magenta>P<c=/>ay the toll "
                      "(%d)", toll);
  }
  if (ch == 'p' || ch == 'P') {
    if (PLR.cash >= toll) {
      PLR.cash -= toll;
      popup("You pay %d credits.  The %s lets you go, laughing.", toll,
            pirate.name.c_str());
      return;
    }
    popup("You can't pay.  The %s opens fire!", pirate.name.c_str());
  } else if (ch == 'r' || ch == 'R') {
    int escape = 40 + PLR.evasion() / 2;
    if (rng(1, 100) <= escape) {
      popup("You burn hard for open space and leave the %s behind.",
            pirate.name.c_str());
      return;
    }
    popup("The %s is faster.  You'll have to fight!", pirate.name.c_str());
  }
  int result = fight(pirate, false);
  if (result == 1) {
    salvage(pirate.name, 0);
  } else if (result == 0) {
    popup("You got away.");
  }
  // A lost battle ends the voyage on the main screen (no crew left)
}

// ---------------------------------------------------------------- survey

void voyage_survey()
{
  Planet* here = planet_at(PLR.posx, PLR.posy);
  if (!here) {
    popup("There is nothing to land on in deep space.");
    return;
  }
  if (!here->uncharted) {
    popup("%s is charted, mapped and settled.  Look for the worlds marked "
          "<c=magenta>?<c=/> on the star map: nobody has surveyed those.",
          here->name.c_str());
    return;
  }
  // Uncharted worlds carry a "?" on the star map; not in sentences
  std::string name = here->name;
  if (!name.empty() && name[name.size() - 1] == '?') {
    name.erase(name.size() - 1);
  }
  if (here->surveyed && here->find != 2) {
    popup("You have already surveyed %s from pole to pole.", name.c_str());
    return;
  }
  if (!query_yn("Land a survey team on %s?  It takes three days.",
                name.c_str())) {
    return;
  }
  WORLD.advance_days(3);
  here->surveyed = true;
  std::stringstream report;
  report << "<c=yellow>Survey of " << name << "<c=/>\n\n";
  report << "A " << here->biome_name << " world, gravity "
         << here->gravity / 100 << "." << (here->gravity / 10) % 10
         << here->gravity % 10 << " g.\n\n";
  // Heavy worlds are hard on landers and on people; a survey scanner
  // picks the landing site and halves the danger
  int scanner = PLR.device_power(DEV_SCANNER);
  if (scanner > 0) {
    report << "<c=ltcyan>Your survey scanner maps the ground before the "
              "lander goes down.<c=/>\n\n";
  }
  if (here->gravity > 150 &&
      rng(1, 100) <= here->gravity / (scanner > 0 ? 8 : 4)) {
    int lost = rng(1, 3);
    PLR.crew_amount -= lost;
    report << "<c=ltred>The lander comes down hard in the crushing gravity: "
           << lost << " of your crew are killed.<c=/>\n\n";
  } else if (one_in(scanner > 0 ? 8 : 4)) {
    int lost = rng(1, 2);
    PLR.crew_amount -= lost;
    report << "<c=ltred>Something in the " << here->biome_name
           << " wilds takes " << lost << " of the survey team.<c=/>\n\n";
  }
  if (here->find == 2) {
    int prize = 40000;
    PLR.cash += prize;
    VOY.finds_value += prize;
    report << "Under the ice lies a door older than every human world.  It\n"
              "opens.  The Precursors' Vault is full of things no one alive\n"
              "can name, and some of them are worth a fortune: <c=yellow>"
           << prize << "<c=/> credits on the open market.\n";
    popup_scrollable("%s", report.str().c_str());
    ending("THE PRECURSOR VAULT.", c_yellow,
"You followed the fragments to the edge of the charts and found what the\n"
"Precursors left behind.  The Vindicator comes home the most famous ship in\n"
"the sector, and the bank can wait for once: the whole galaxy wants to buy\n"
"you a drink.", " the Precursor Vault");
    voyage_forget_save();
    VOY.game_over = true;
    return;
  }
  int value = rng(500, 2500) * here->gravity / 100;
  if (scanner > 0) {
    value = (value * 3) / 2;
  }
  PLR.cash += value;
  VOY.finds_value += value;
  report << "The team brings back samples and salvage worth <c=yellow>"
         << value << "<c=/> credits.\n";
  if (here->find == 1) {
    VOY.fragments++;
    report << "\nAnd in a buried chamber: a <c=pink>Precursor star chart "
              "fragment<c=/>, " << VOY.fragments << " of 3.\n";
    if (VOY.fragments >= 3 && !VOY.vault_revealed) {
      reveal_vault();
      report << "\nThe three fragments fit together.  They point to a world\n"
                "on the far edge of the map, marked <c=yellow>*<c=/>: the "
                "<c=yellow>Precursor Vault<c=/>.\n";
    }
  }
  voyage_log("survey %s value %d fragments %d", here->name.c_str(), value,
             VOY.fragments);
  popup_scrollable("%s", report.str().c_str());
}

void voyage_hire_crew()
{
  Planet* here = planet_at(PLR.posx, PLR.posy);
  if (!here || here->uncharted) {
    popup("There is nobody here to hire.");
    return;
  }
  int room = PLR.bunks() - PLR.crew_amount;
  if (room <= 0) {
    popup("Your berths are full.");
    return;
  }
  int cost = 150;
  int n = int_input_popup("Hire how many spacers at %d credits each? "
                          "(room for %d)", cost, room);
  if (n <= 0) {
    return;
  }
  if (n > room) {
    n = room;
  }
  if (n * cost > PLR.cash) {
    n = PLR.cash / cost;
  }
  PLR.cash -= n * cost;
  PLR.crew_amount += n;
  popup("%d spacers sign on.", n);
}

// The voyage on the main screen, under the welcome text
void voyage_overlay(Window& w)
{
  if (VOY.debt_cleared) {
    w.putstr(10, 14, c_ltgreen, c_black, "Debt paid: a free trader.");
  } else {
    w.putstr(10, 14, c_yellow, c_black, "Clear the debt by the");
    w.putstr(10, 15, c_yellow, c_black, "end of the year 3004.");
  }
  std::stringstream crew, frag;
  crew << "Crew aboard: " << PLR.crew_amount;
  frag << "Chart fragments: " << VOY.fragments << " of 3";
  w.putstr(10, 17, c_ltgray, c_black, crew.str());
  w.putstr(10, 18, (VOY.fragments ? c_pink : c_ltgray), c_black, frag.str());
  w.putstr(10, 19, c_ltgray, c_black, "Record: " + voyage_record_name());
  w.putstr(10, 20, c_dkgray, c_black, "V  survey this world");
  w.putstr(10, 21, c_dkgray, c_black, "H  hire crew");
}
