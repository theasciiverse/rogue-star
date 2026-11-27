#ifndef _SHIP_H_
#define _SHIP_H_

#include <string>
#include <vector>
#include "goods.h"
#include "glyph.h"

struct Ship_part_type
{
  std::string name;
  int max_hp;
  int mass;
  int cost;
  int crew_requirement;
  Ship_part_type(std::string N = "NULL", int MHP = 0, int M = 0, int C = 0,
                 int CR = 0) :
    name (N), max_hp (MHP), mass (M), cost (C), crew_requirement (CR) {};
  virtual bool is_weapon()  { return false; }
  virtual bool is_armor()   { return false; }
  virtual bool is_device()  { return false; }
  virtual bool is_cargo()   { return false; }
  virtual bool is_engine()  { return false; }
};

struct SP_weapon : public Ship_part_type
{
  SP_weapon(std::string N = "NULL", int MHP = 0, int M = 0, int C = 0,
                                    int CR = 0,
                                    glyph S = glyph(), int D = 0, int FR = 0,
                                    int A = 0, int R = 0, int EMP = 0) :
    Ship_part_type(N, MHP, M, C, CR), 
    symbol (S), damage (D), fire_rate (FR), accuracy (A), range (R),
    emp (EMP) {};
  virtual bool is_weapon()  { return true; }
  glyph symbol;
  int damage;
  int fire_rate;
  int accuracy;
  int range;  // Asciiverse: the farthest it reaches, in the battle's units
  int emp;    // Asciiverse: turns a part it reaches is knocked out (ion guns)
};

struct SP_armor : public Ship_part_type
{
  SP_armor(std::string N = "NULL", int MHP = 0, int M = 0, int C = 0,
                                   int CR = 0,
                                   int P = 0, int E = 0) :
    Ship_part_type(N, MHP, M, C, CR), 
    physical (P), energy (E) {};
  virtual bool is_armor()   { return true; }
  int physical;
  int energy;
};

// Asciiverse: Whales left one "test device"; these are the devices it
// stood in for.
enum Device_kind
{
  DEV_NULL = 0,
  DEV_TARGETING,  // + power to every gun's accuracy
  DEV_FUEL_TANK,  // + power to the fuel tank
  DEV_ECM,        // + power to evasion
  DEV_DRONES,     // repairs power hit points a turn in battle
  DEV_SCANNER,    // surveys: safer landings, richer finds
  NUM_DEVICES
};

struct SP_device : public Ship_part_type
{
  SP_device(std::string N = "NULL", int MHP = 0, int M = 0, int C = 0,
                                    int CR = 0,
            Device_kind K = DEV_NULL, int P = 0) :
    Ship_part_type(N, MHP, M, C, CR), kind (K), power (P)
    {};
  virtual bool is_device()  { return true; }
  Device_kind kind;
  int power;
};

struct SP_cargo : public Ship_part_type
{
  SP_cargo(std::string N = "NULL", int MHP = 0, int M = 0, int C = 0,
                                   int CR = 0,
                                   int B = 0, int V = 0) :
    Ship_part_type(N, MHP, M, C, CR),
    bunks (B), volume (V) {};
  virtual bool is_cargo()   { return true; }
  int bunks;
  int volume;
};

struct SP_engine : public Ship_part_type
{
  SP_engine(std::string N = "NULL", int MHP = 0, int M = 0, int C = 0,
                                    int CR = 0,
            Good_id F = GOOD_NULL, int PO = 0, int MB = 0, int IS = 0,
            int ES = 0) :
    Ship_part_type(N, MHP, M, C, CR),
    fuel (F), power_output (PO), mass_breakpoint (MB),
    interstellar_speed (IS), evasive_speed (ES) {};

  virtual bool is_engine()  { return true; }
  Good_id fuel;
  int power_output; // = (mass * distance) / fuel
  int mass_breakpoint; // power_output and speed are halved above this
  int interstellar_speed;
  int evasive_speed;
};

enum Ship_part_id
{
  SP_NULL = 0,
  SP_PLASMA,
  SP_PLATING,
  SP_SHIELD,
  SP_TARGETING,     // targeting unit, was Whales' "test device"; same place, so saves hold
  SP_CARGO_BAY,
  SP_BERTH,
  SP_ENGINE,
// Asciiverse: new parts go at the end, since saves store a part's place
  SP_MASS_DRIVER,
  SP_LASER,
  SP_MISSILES,
  SP_ION,
  SP_HEAVY_PLATING,
  SP_DEFLECTOR,
  SP_FUEL_TANK,
  SP_ECM,
  SP_DRONES,
  SP_SCANNER,
  SP_LARGE_HOLD,
  SP_QUARTERS,
  SP_ENGINE_RAW,
  SP_ENGINE_HYDROGEN,
  SP_ENGINE_FUSION,
  NUM_SP
};

struct Ship_part
{
  Ship_part_type *type;
  int hp;
  int charge;
  int emp;

  Ship_part(Ship_part_type *T = NULL);

  std::string hp_color_tag();

  int sell_price();

  bool usable();

  void repair();
};

struct Manifest
{
  Manifest();
  ~Manifest(){};

  void add_good(Good_id good, int am, int pr);
  bool rem_good(Good_id good, int am);

  int amount[NUM_GOODS];
  int price [NUM_GOODS];
};

struct Ship
{
  std::string name;
  std::vector<Ship_part> parts;
  Manifest cargo;
  int posx, posy;
  int cash, debt;
  int rep_trader, rep_combat, rep_criminal;

  int trade_volume, rep_trade_accel;

  int crew_amount, crew_morale;

  Ship();
  ~Ship(){};

  void init();

  void add_part(Ship_part_id type);
  void add_part(Ship_part_type *type);
  void add_part(Ship_part part);

  void update_rep();

  Ship_part* get_engine();
  std::string engine_name();
  int fuel_remaining();
  int fuel_cap();
  Good_id fuel_type();

  int cargo_remaining();
  int total_mass();
  int mass_breakpoint();

  int speed();
  int combat_speed();
  int evasion();
  int fuel_economy();

  int travel_time(int distance);
  int travel_cost(int distance);

  void travel_to(int index);
  void expend_fuel(int amount);
  void add_fuel(int amount);
  void fill_tank();

  int skeleton_crew();
  int full_crew();
  int bunks();          // Asciiverse: room aboard for crew

// Asciiverse: devices, ranges and the one-engine rule
  int device_power(Device_kind kind);
  int weapon_range();   // the longest reach of a working gun
  void install_engine(Ship_part_type *type);

  int armor();
  int shields();
  std::string weapon_symbols();
  std::string armor_meter();
  std::string shields_meter();
  std::string engine_meter();

  void prep_for_battle();
  void hit_hull(int damage);
  void hit_part(int index, int damage);
  
  std::string morale_level_name();
};

enum NPC_ship_id
{
  NPCSHIP_NULL = 0,
  NPCSHIP_FIGHTER,
  NPCSHIP_MAX
};

#endif
