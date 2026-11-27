#include "battle.h"
#include "cuss.h"
#include "window.h"
#include "rng.h"
#include <sstream>

/* TODO: Large parts of this file need refactoring.  For example, the code for
 * the player firing a weapon at an enemy, and the code for an enemy firing a
 * weapon at the player, are completely seperate.  They should be a single
 * function.
 */

Battle::Battle()
{
  crew   = CREW_NULL;
  engine = ENGINE_EVADE;
  target = -1;
  can_surrender = false;
}

Battle::~Battle()
{
}

void Battle::add_enemy(Ship enemy)
{
  Combat_ship tmp;
  tmp.ship   = enemy;
  tmp.crew   = CREW_REPAIR;
  tmp.engine = ENGINE_CLOSE;
  tmp.range  = 1000;
  tmp.runs   = false;
  enemies.push_back(tmp);
}

void Battle::init()
{
  PLR.prep_for_battle();
  for (int i = 0; i < enemies.size(); i++) {
    enemies[i].ship.prep_for_battle();
  }
}

int Battle::main_loop()
{
// Asciiverse: Whales' battle screen layout (cuss/i_battle.cuss) was never
// finished and draws none of its fields, so the battle is drawn here, plain,
// over his battle rules (update_ranges, player_turn, enemy_turn).
  Window w(0, 0, 80, 24);
  std::vector<std::string> log;
  if (target < 0 && !enemies.empty()) {
    target = 0;
  }
  while (true) {
    for (int i = 0; i < messages.size(); i++) {
      log.push_back(messages[i]);
    }
    messages.clear();
    while (log.size() > 8) {
      log.erase(log.begin());
    }
    w.clear();
    w.putstr(1, 0, c_yellow, c_black, "SHIP TO SHIP");
    w.putstr(48, 0, c_dkgray, c_black, "Space: next turn   ?: help");
    std::stringstream crew;
    crew << "Crew " << PLR.crew_amount << " (needs " << PLR.skeleton_crew()
         << ", full " << PLR.full_crew() << ")";
    w.putstr(1, 2, c_white, c_black, PLR.name);
    w.putstr(1, 3, c_ltgray, c_black, crew.str());
    w.putstr(1, 4, c_ltgray, c_black, "Armor   " + PLR.armor_meter());
    w.putstr(1, 5, c_ltgray, c_black, "Shields " + PLR.shields_meter());
    w.putstr(1, 6, c_ltgray, c_black, "Crew task:   " + Crew_task_name[crew_task_index()]);
    w.putstr(1, 7, c_ltgray, c_black, "Engine task: " + Engine_task_name[engine]);
// Asciiverse: the guns, their reach, and whether they reach the target
    int trange = (target >= 0 && target < enemies.size() ?
                  enemies[target].range : -1);
    int gy = 8;
    for (int i = 0; i < PLR.parts.size() && gy < 12; i++) {
      if (!PLR.parts[i].type->is_weapon()) {
        continue;
      }
      SP_weapon* wd = static_cast<SP_weapon*>(PLR.parts[i].type);
      std::stringstream gss;
      gss << wd->symbol.text_formatted() << " " << wd->name << ", reach "
          << wd->range << ": ";
      if (!PLR.parts[i].usable()) {
        gss << (PLR.parts[i].hp > 0 ? "<c=ltblue>ion-struck<c=/>" :
                                      "<c=red>wrecked<c=/>");
      } else if (trange > wd->range) {
        gss << "<c=dkgray>out of reach<c=/>";
      } else if (PLR.parts[i].charge < wd->fire_rate) {
        gss << "<c=yellow>charging<c=/>";
      } else {
        gss << "<c=ltgreen>ready<c=/>";
      }
      w.putstr(1, gy++, c_ltgray, c_black, gss.str());
    }
    for (int i = 0; i < enemies.size() && i < 3; i++) {
      Ship* en = &(enemies[i].ship);
      int y = 2 + i * 4;
      std::stringstream rng_ss;
      rng_ss << "range " << enemies[i].range << ", crew " << en->crew_amount;
      w.putstr(42, y, (i == target ? c_ltred : c_white), c_black,
               (i == target ? "> " : "  ") + en->name);
      w.putstr(44, y + 1, c_ltgray, c_black, rng_ss.str());
      w.putstr(44, y + 2, c_ltgray, c_black, "Armor " + en->armor_meter());
      w.putstr(44, y + 3, c_ltgray, c_black, "Shields " + en->shields_meter());
    }
    for (int i = 0; i < log.size(); i++) {
      w.putstr(1, 14 + i, c_ltgray, c_black, log[i]);
    }
    w.putstr(1, 23, c_dkgray, c_black, (can_surrender ?
             "C crew task   E engine   T target   S surrender" :
             "C crew task   E engine (close in, evade, flee)   T target"));
    w.refresh();

    long ch = getch();
    if (ch == ' ' || ch == '\n' || ch == '\r' || ch == KEY_ENTER) {
      if (target < 0 && !enemies.empty()) {
        target = 0;
      }
      update_ranges();
      player_turn();
      enemy_turn();
      int result = check_end();
      if (result != 2) {
        for (int i = 0; i < messages.size(); i++) {
          log.push_back(messages[i]);
        }
        messages.clear();
        return result;
      }
    } else if (ch == 'c' || ch == 'C') {
      set_crew_task();
    } else if (ch == 'e' || ch == 'E') {
      set_engine_task();
    } else if (ch == 't' || ch == 'T') {
      if (!enemies.empty()) {
        target = (target + 1) % enemies.size();
      }
    } else if ((ch == 's' || ch == 'S') && can_surrender) {
      if (query_yn("Cut your engines and surrender?")) {
        return -2;
      }
    } else if (ch == '?') {
      popup_scrollable("\
<c=yellow>Ship to ship<c=/>\n\n\
Each turn your guns fire at your target as they charge.  Press \
<c=magenta>Space<c=/> to play a turn.\n\n\
<c=magenta>T<c=/>  change target\n\
<c=magenta>C<c=/>  set your crew's task: repair, fix EMP, help the engine, \
or man the weapons\n\
<c=magenta>E<c=/>  set the engine: evade, close in, or flee\n\n\
Every gun has a reach: it holds its fire until the target is that close.  \
The fight opens at range 1000 and they lose you past 2500.  Mass drivers \
want you close; lasers and missiles reach far.  Ion cannons knock parts out \
for a few turns once the shields are down; set the crew to fix them.\n\n\
A ship whose crew is lost is out of the fight, and one with every gun \
wrecked strikes its colours.  Flee far enough and they lose you.  Police \
and bounty hunters take prisoners: <c=magenta>S<c=/> surrenders.\n\n\
Press <c=magenta>Enter<c=/> or <c=magenta>Esc<c=/> to close this help.");
    }
  }
  return 0;
}

int Battle::crew_task_index()
{
  return int(crew);
}

// Asciiverse: a battle ends when one side has no crew left, or when every
// enemy has been left far behind.  Returns 2 while the fight goes on.
int Battle::check_end()
{
  for (int i = 0; i < enemies.size(); i++) {
    bool armed = false;
    for (int n = 0; n < enemies[i].ship.parts.size(); n++) {
      if (enemies[i].ship.parts[n].type->is_weapon() &&
          enemies[i].ship.parts[n].hp > 0) {
        armed = true;
      }
    }
    if (enemies[i].ship.crew_amount <= 0) {
      add_message(enemies[i].ship.name + " falls silent: its crew is lost!");
      enemies.erase(enemies.begin() + i);
      i--;
    } else if (!armed) {
      add_message(enemies[i].ship.name + " has no guns left and strikes its "
                  "colours!");
      enemies.erase(enemies.begin() + i);
      i--;
    }
  }
  if (target >= int(enemies.size())) {
    target = (enemies.empty() ? -1 : 0);
  }
  if (PLR.crew_amount <= 0) {
    return -1;
  }
  if (enemies.empty()) {
    return 1;
  }
  bool all_far = true;
  for (int i = 0; i < enemies.size(); i++) {
    if (enemies[i].range < 2500) {
      all_far = false;
    }
  }
  return (all_far ? 0 : 2);
}

void Battle::update_ranges()
{
  int speed = PLR.combat_speed();
  if (crew == CREW_ENGINE) {
    speed *= 1.1;
  }
  switch (engine) {
    case ENGINE_JUMP:   // Asciiverse: jumping away is fleeing at full burn
      for (int i = 0; i < enemies.size(); i++) {
        enemies[i].range += speed;
      }
    case ENGINE_FLEE:
      for (int i = 0; i < enemies.size(); i++) {
        enemies[i].range += speed;
      }
      break;

    case ENGINE_CLOSE:
      for (int i = 0; i < enemies.size(); i++) {
        if (i == target) {
          enemies[i].range -= speed;
        } else { // We're probably getting close anyway...
          enemies[i].range -= rng(0, speed);
        }
        if (enemies[i].range < 0) {
          enemies[i].range = 0;
        }
      }
      break;
  }

  for (int i = 0; i < enemies.size(); i++) {
    speed = enemies[i].ship.combat_speed();
    if (enemies[i].crew == CREW_ENGINE) {
      speed *= 1.1;
    }

    switch (enemies[i].engine) {

      case ENGINE_FLEE:
        enemies[i].range += speed;
        break;

      case ENGINE_CLOSE:
        enemies[i].range -= speed;
        break;
    }

    if (enemies[i].range < 0) {
      enemies[i].range = 0;
    }
  }
}

void Battle::player_turn()
{
// Asciiverse: Whales' two copies of the firing code ("TODO: Implment weapon
// ranges", and his note that they should be one function) are fire_guns
// now, and the crew and shield work is upkeep, for both sides.
  if (target >= 0 && target < enemies.size()) {
    fire_guns(PLR, crew, enemies[target].ship, enemies[target].range, true);
  } else {
    for (int i = 0; i < PLR.parts.size(); i++) {
      if (PLR.parts[i].type->is_weapon() && PLR.parts[i].usable()) {
        SP_weapon* weap_data = static_cast<SP_weapon*>(PLR.parts[i].type);
        if (PLR.parts[i].charge < weap_data->fire_rate) {
          PLR.parts[i].charge++;
        }
      }
    }
  }
  upkeep(PLR, crew);
}

void Battle::enemy_turn()
{
  for (int n = 0; n < enemies.size() && n < 3; n++) {
    fire_guns(enemies[n].ship, enemies[n].crew, PLR, enemies[n].range, false);
    upkeep(enemies[n].ship, enemies[n].crew);
    enemy_orders(enemies[n]);
  }
}

// Each gun charges; a charged gun fires if the target is within its reach,
// and otherwise holds its charge until it is.
void Battle::fire_guns(Ship &shooter, Crew_task shooter_crew, Ship &target,
                       int range, bool player)
{
  bool held = false, fired = false;
  for (int i = 0; i < shooter.parts.size(); i++) {
    if (!shooter.parts[i].type->is_weapon() || !shooter.parts[i].usable()) {
      continue;
    }
    SP_weapon* weap_data = static_cast<SP_weapon*>(shooter.parts[i].type);
    if (shooter.parts[i].charge < weap_data->fire_rate) {
      shooter.parts[i].charge++;
      continue;
    }
    if (range > weap_data->range) {
      held = true;
      continue;
    }
    shooter.parts[i].charge = 0;
    fired = true;
    std::stringstream mess_text;
    if (player) {
      mess_text << "You fire your " << weap_data->name << " at " <<
                   target.name << "!";
    } else {
      mess_text << shooter.name << " fires its " << weap_data->name << "!";
    }
    add_message(mess_text.str());
    int plr_roll = (weap_data->accuracy * shooter.parts[i].hp) /
                    weap_data->max_hp;
    if (shooter_crew == CREW_WEAPONS) {
      plr_roll++; // TODO: More?
    }
    plr_roll += shooter.device_power(DEV_TARGETING);
    int tar_roll = target.evasion() + range / 250;
    if (rng(0, plr_roll) >= rng(0, tar_roll)) {
      hit_with_weapon(target, shooter.parts[i]);
    } else {
      add_message(player ? "You miss!" : "They miss!");
    }
  }
  if (held && !fired && player) {
    std::stringstream mess_text;
    mess_text << "The " << target.name << " is out of reach (range " << range
              << "); guns holding.";
    add_message(mess_text.str());
  }
}

// The crew's task, the repair drones, ion damage wearing off and the
// shields recharging
void Battle::upkeep(Ship &ship, Crew_task ship_crew)
{
// TODO: When we eventually get Officers it'd be nice to use their talents here
// TODO: Also modify based on how much crew we have (extras?)
  switch (ship_crew) {

    case CREW_REPAIR:
      for (int i = 0; i < ship.parts.size(); i++) {
        if (ship.parts[i].hp < ship.parts[i].type->max_hp) {
          ship.parts[i].hp++;
        }
      }
      break;

    case CREW_EMP_REPAIR:
      for (int i = 0; i < ship.parts.size(); i++) {
        if (ship.parts[i].emp > 0) {
          ship.parts[i].emp--;
        }
      }
      break;
  }

  int drones = ship.device_power(DEV_DRONES);
  for (int i = 0; i < ship.parts.size() && drones > 0; i++) {
    if (ship.parts[i].hp > 0 &&
        ship.parts[i].hp < ship.parts[i].type->max_hp) {
      ship.parts[i].hp++;
      drones--;
    }
  }

  for (int i = 0; i < ship.parts.size(); i++) {
    if (ship.parts[i].emp > 0 && one_in(3)) {
      ship.parts[i].emp--;
    }
  }

// Finally, recharge shields
  for (int i = 0; i < ship.parts.size(); i++) {
    if (ship.parts[i].type->is_armor() && ship.parts[i].usable()) {
      SP_armor* armor_data = static_cast<SP_armor*>(ship.parts[i].type);
      if (armor_data->energy > 0 && ship.parts[i].charge < 100) {
        ship.parts[i].charge++;
      }
    }
  }
}

// A ship that outranges you stands off beyond your guns' reach and fires
// from there; any other closes right in, as Whales' always did.  With no
// gun working it runs.  Its crew fixes ion damage first, then repairs.
void Battle::enemy_orders(Combat_ship &en)
{
  bool emp = false, damaged = false;
  for (int i = 0; i < en.ship.parts.size(); i++) {
    if (en.ship.parts[i].emp > 0) {
      emp = true;
    }
    if (en.ship.parts[i].hp < en.ship.parts[i].type->max_hp) {
      damaged = true;
    }
  }
  en.crew = (emp ? CREW_EMP_REPAIR : (damaged ? CREW_REPAIR : CREW_WEAPONS));
  int reach = en.ship.weapon_range();
  if (en.runs) {
    en.engine = ENGINE_FLEE;
  } else if (reach == 0) {
    en.engine = (emp ? ENGINE_EVADE : ENGINE_FLEE);
  } else {
    int yours = PLR.weapon_range();
    if (reach > yours + 200) {
      int want = yours + 100;  // out of your reach, inside its own
      if (en.range > reach - 100) {
        en.engine = ENGINE_CLOSE;
      } else if (en.range < want) {
        en.engine = ENGINE_FLEE;
      } else {
        en.engine = ENGINE_EVADE;
      }
    } else {
      en.engine = ENGINE_CLOSE;
    }
  }
}

void Battle::hit_with_weapon(Ship &ship, Ship_part &weapon)
{
  if (!weapon.type->is_weapon()) {
    debugmsg("Ran hit_with_weapon using %s as a weapon!",
             weapon.type->name.c_str());
    return;
  }

  std::string You  = (&ship == &PLR ? "They" : "You"  ),
              your = (&ship == &PLR ? "your" : "their");

  SP_weapon* weap_data = static_cast<SP_weapon*>(weapon.type);
  int damage = weap_data->damage;
  damage = rng(damage / 2, damage);

  int hit = rng(0, ship.parts.size() + 10);
  if (hit >= ship.parts.size()) { // We hit the hull, not any particular part
    ship.hit_hull(damage);
    add_message( You + " hit " + your + " hull!" );
  } else {
    std::string part_name = ship.parts[hit].type->name;
    ship.hit_part(hit, damage);
    add_message( You + " hit " + your + " " + part_name + "!");
  }
// Asciiverse: an ion gun's blast knocks a part out once the shields are down
  if (weap_data->emp > 0 && ship.shields() == 0 && !ship.parts.empty()) {
    int idx = (hit < ship.parts.size() ? hit : rng(0, ship.parts.size() - 1));
    ship.parts[idx].emp += weap_data->emp;
    add_message("The ion blast knocks out " + your + " " +
                ship.parts[idx].type->name + "!");
  }
}

void Battle::add_message(std::string message)
{
  messages.push_back(message);
}

void Battle::set_crew_task()
{
  bool need_emp_repair = false, need_repair = false;
  for (int i = 0; i < PLR.parts.size(); i++) {
    if (PLR.parts[i].emp > 0) {
      need_emp_repair = true;
    }
    if (PLR.parts[i].hp < PLR.parts[i].type->max_hp) {
      need_repair = true;
    }
  }

  std::vector<std::string> options;
  for (int i = 0; i < NUM_CREW_TASKS; i++) {
    if ( Crew_task(i) == CREW_REPAIR && !need_repair) {
      std::stringstream opt;
      opt << "<c=dkgray>" << Crew_task_name[i] << "<c=/>";
      options.push_back(opt.str());
    } else if (Crew_task(i) == CREW_EMP_REPAIR && !need_emp_repair) {
      std::stringstream opt;
      opt << "<c=dkgray>" << Crew_task_name[i] << "<c=/>";
      options.push_back(opt.str());
    } else {
      options.push_back( Crew_task_name[i] );
    }
  }

  int choice = menu_vec("Crew task:", options);
  crew = Crew_task(choice);
}

void Battle::set_engine_task()
{
  std::vector<std::string> options;
  for (int i = 1; i < NUM_ENGINE_TASKS; i++) { // Start with 1 since 0 is NULL
    options.push_back( Engine_task_name[i] );
  }
  int choice = menu_vec("Engine task:", options);
  engine = Engine_task(choice + 1); // + 1 since we started with 1 above
}

void Battle::display_weapon_symbols()
{
  std::string output;
  for (int i = 0; i < NUM_SP; i++) {
    if (PARTS[i]->is_weapon()) {
      SP_weapon* weap_data = static_cast<SP_weapon*>(PARTS[i]);
      std::stringstream data_ss;
      data_ss << weap_data->symbol.text_formatted() << ' ' <<
                 weap_data->name;
    }
  }
  popup_fullscreen(output.c_str());
}

void Battle::set_target(Window &w_battle)
{
  for (int i = 0; i < enemies.size() && i < 3; i++) {
    std::stringstream letter;
    int y = 3 + 8 * i;
    w_battle.putch(53, y, c_magenta, c_black, 'A' + i);
    w_battle.putch(52, y - 1, c_white,   c_black, LINE_OXXO);
    w_battle.putch(53, y - 1, c_white,   c_black, LINE_OXOX);
    w_battle.putch(54, y - 1, c_white,   c_black, LINE_OOXX);
    w_battle.putch(52, y    , c_white,   c_black, LINE_XOXO);
    w_battle.putch(53, y    , c_magenta, c_black, 'A' + i  );
    w_battle.putch(54, y    , c_white,   c_black, LINE_XOXO);
    w_battle.putch(52, y + 1, c_white,   c_black, LINE_XXOO);
    w_battle.putch(53, y + 1, c_white,   c_black, LINE_OXOX);
    w_battle.putch(54, y + 1, c_white,   c_black, LINE_XOOX);
  }

  w_battle.refresh();
  long ch = getch();
  if (ch == 'a' || ch == 'A') {
    target = 0;
  } else if (ch == 'b' || ch == 'B') {
    target = 1;
  } else if (ch == 'c' || ch == 'C') {
    target = 2;
  } else {
    target = -1;
  }
}
