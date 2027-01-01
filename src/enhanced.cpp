#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <cstdlib>
#include <ctime>
#include <algorithm>
#include <vector>
#include <string>
#include <map>
namespace z {
extern "C" {
#define vec3_origin zaero_zero_vector
#include "header/local.h"
#undef vec3_origin
game_export_t *ZaeroAPI(const game_import_t *);
extern edict_t *pm_passent;
void walkmonster_start_go(edict_t *);
}
}
#include "cleanup.h"
#include "bg_local.h"

struct edict_t : edict_shared_t {};
struct gclient_t : gclient_shared_t {};
static game_import_t engine;
static game_export_t api;
static z::game_export_t *classic;
static std::vector<edict_t> entities;
static std::vector<gclient_t> clients;
static std::map<const csurface_t *, z::csurface_t> surfaces;
static std::map<cvar_t *, z::cvar_t> variables;
static uint32_t elapsed;
static std::vector<int> weapons, ammo, powerups;
static const char *selected;

static vec3_t vec(const float *v)
{
    return v ? vec3_t{v[0],v[1],v[2]} : vec3_t{};
}

static void copy(float *out, const vec3_t &v)
{
    for (int i=0; i<3; ++i) out[i]=v[i];
}

static edict_t *modern(const z::edict_t *e)
{
    return e ? &entities[e-classic->edicts] : nullptr;
}

static z::edict_t *old(const edict_t *e)
{
    return e ? classic->edicts+(e-api.edicts) : nullptr;
}

static contents_t mask(int m)
{
    if (m & CONTENTS_MONSTER) m |= CONTENTS_PLAYER;
    return contents_t(m);
}

static void publish(z::edict_t *src)
{
    auto &dst=*modern(src);
    auto &s=src->s;
    dst.inuse=src->inuse;
    dst.s.number=src-classic->edicts;
    dst.client=src->client && dst.s.number && dst.s.number<=clients.size()
        ? &clients[dst.s.number-1] : nullptr;
    dst.s.origin=vec(s.origin);
    dst.s.old_origin=vec(s.old_origin);
    dst.s.angles=vec(s.angles);
    dst.s.modelindex=s.modelindex;
    dst.s.modelindex2=s.modelindex2;
    dst.s.modelindex3=s.modelindex3;
    dst.s.modelindex4=s.modelindex4;
    dst.s.frame=s.frame;
    dst.s.skinnum=s.skinnum;
    dst.s.effects=effects_t(uint32_t(s.effects));
    dst.s.renderfx=renderfx_t(s.renderfx);
    dst.s.sound=s.sound;
    dst.s.event=entity_event_t(s.event);
    dst.svflags=svflags_t(src->svflags | (dst.client ? SVF_PLAYER : 0));
    dst.mins=vec(src->mins);
    dst.maxs=vec(src->maxs);
    dst.solid=solid_t(src->solid);
    dst.clipmask=mask(src->clipmask);
    dst.owner=modern(src->owner);
    dst.s.owner=dst.owner ? int(dst.owner-api.edicts) : 0;
}

static void link(z::edict_t *e, const char *model=nullptr)
{
    publish(e);
    auto *d=modern(e);
    if (model) {
        engine.setmodel(d,model);
        e->s.modelindex=d->s.modelindex;
        copy(e->mins,d->mins);
        copy(e->maxs,d->maxs);
    } else engine.linkentity(d);
    copy(e->absmin,d->absmin);
    copy(e->absmax,d->absmax);
    copy(e->size,d->size);
    e->s.solid=d->s.solid;
    e->linkcount=d->linkcount;
    e->areanum=d->areanum;
    e->areanum2=d->areanum2;
}

static z::trace_t trace(const float *a,const float *mins,const float *maxs,
                        const float *b,const z::edict_t *pass,int contents)
{
    auto lo=vec(mins), hi=vec(maxs);
    auto t=engine.trace(vec(a),&lo,&hi,vec(b),modern(pass),mask(contents));
    z::trace_t r{};
    r.allsolid=t.allsolid;
    r.startsolid=t.startsolid;
    r.fraction=t.fraction;
    copy(r.endpos,t.endpos);
    copy(r.plane.normal,t.plane.normal);
    r.plane.dist=t.plane.dist;
    r.plane.type=t.plane.type;
    r.plane.signbits=t.plane.signbits;
    r.contents=t.contents;
    r.ent=old(t.ent);
    if (t.surface) {
        auto &s=surfaces[t.surface];
        memcpy(s.name,t.surface->name,sizeof(s.name)-1);
        s.flags=t.surface->flags;
        s.value=t.surface->value;
        r.surface=&s;
    }
    return r;
}

static pmove_state_t movement(const z::pmove_state_t &s,int height)
{
    constexpr pmtype_t types[]={PM_NORMAL,PM_NOCLIP,PM_DEAD,PM_GIB,PM_FREEZE};
    pmove_state_t m{};
    m.pm_type=types[s.pm_type];
    m.gravity=s.gravity;
    m.pm_flags=pmflags_t(s.pm_flags);
    m.pm_time=s.pm_time*8;
    m.viewheight=height;
    for (int i=0;i<3;i++) {
        m.origin[i]=s.origin[i]*0.125f;
        m.velocity[i]=s.velocity[i]*0.125f;
        m.delta_angles[i]=s.delta_angles[i]*(360.f/65536);
    }
    return m;
}

static usercmd_t command;
static void movePlayer(z::pmove_t *p)
{
    pmove_t m{};
    m.player=modern(z::pm_passent);
    m.s=movement(p->s,z::pm_passent->viewheight);
    m.cmd=command;
    m.cmd.forwardmove=p->cmd.forwardmove;
    m.cmd.sidemove=p->cmd.sidemove;
    m.snapinitial=p->snapinitial;
    m.trace=engine.trace;
    m.pointcontents=engine.pointcontents;
    m.clip=[](const vec3_t &a,const vec3_t *lo,const vec3_t *hi,const vec3_t &b,contents_t c){
        return engine.clip(api.edicts,a,lo,hi,b,c);
    };
    Pmove(&m);
    for (int i=0;i<3;i++) {
        p->s.origin[i]=std::clamp(std::round(m.s.origin[i]*8),-32768.f,32767.f);
        p->s.velocity[i]=std::clamp(std::round(m.s.velocity[i]*8),-32768.f,32767.f);
        p->s.delta_angles[i]=int(m.s.delta_angles[i]*(65536.f/360));
    }
    p->s.pm_flags=m.s.pm_flags & 127;
    p->s.pm_time=(m.s.pm_time+4)/8;
    copy(p->mins,m.mins);
    copy(p->maxs,m.maxs);
    copy(p->viewangles,m.viewangles);
    p->viewheight=m.s.viewheight;
    p->groundentity=old(m.groundentity);
    p->waterlevel=m.waterlevel;
    p->watertype=m.watertype;
    for (uint32_t i=0;i<m.touch.num;i++)
        if (auto *e=old(m.touch.traces[i].ent)) p->touchents[p->numtouch++]=e;
}

static void setupWheel()
{
    weapons.clear();
    ammo.clear();
    powerups.clear();
    for (int i=1;i<z::itemlist_len;i++) {
        auto &it=z::itemlist[i];
        if (!it.icon || !it.classname || !it.pickup_name) continue;
        if (it.weaponthink && strcmp(it.classname,"weapon_push")) weapons.push_back(i);
        else if (it.use && !it.weaponthink) powerups.push_back(i);
        if ((it.flags & 2) || !strcmp(it.classname,"ammo_a2k")) ammo.push_back(i);
    }
    if (ammo.size()>AMMO_MAX || weapons.size()>MAX_WHEEL_ITEMS || powerups.size()>POWERUP_MAX)
        engine.Com_Error("Zaero wheel overflow");
    for (int i=0;i<int(ammo.size());i++)
        engine.configstring(CS_WHEEL_AMMO+i,G_Fmt("{}|{}",ammo[i],engine.imageindex(z::itemlist[ammo[i]].icon)).data());
    for (int i=0;i<int(weapons.size());i++) {
        auto &it=z::itemlist[weapons[i]];
        int slot=-1;
        for (int j=0;j<int(ammo.size());j++)
            if (it.ammo && !_stricmp(z::itemlist[ammo[j]].pickup_name,it.ammo)) slot=j;
        engine.configstring(CS_WHEEL_WEAPONS+i,G_Fmt("{}|{}|{}|{}|0|{}|1|{}",weapons[i],
            engine.imageindex(it.icon),slot,slot<0 ? 0 : (ammo[slot]==weapons[i] ? 1 : it.quantity),
            i,int(it.drop!=nullptr)).data());
    }
    for (int i=0;i<int(powerups.size());i++) {
        auto &it=z::itemlist[powerups[i]];
        engine.configstring(CS_WHEEL_POWERUPS+i,G_Fmt("{}|{}|0|{}|{}|-1",powerups[i],
            engine.imageindex(it.icon),i,int(it.drop!=nullptr)).data());
    }
}

static void playerState(z::edict_t *e)
{
    auto &c=*e->client;
    auto &s=c.ps;
    auto &d=modern(e)->client->ps;
    d.pmove=movement(s.pmove,c.zCameraTrack || z::level.intermissiontime ? 0 : e->viewheight);
    if (c.zCameraTrack) d.pmove.pm_flags |= PMF_NO_POSITIONAL_PREDICTION|PMF_NO_ANGULAR_PREDICTION;
    d.viewangles=vec(s.viewangles);
    d.viewoffset=vec(s.viewoffset);
    d.viewoffset.z-=d.pmove.viewheight;
    d.kick_angles=vec(s.kick_angles);
    d.gunangles=vec(s.gunangles);
    d.gunoffset=vec(s.gunoffset);
    d.gunindex=s.gunindex;
    d.gunframe=s.gunframe;
    d.fov=s.fov;
    d.rdflags=refdef_flags_t(s.rdflags);
    std::copy_n(s.blend,4,d.screen_blend.begin());
    std::copy_n(s.stats,32,d.stats.begin());
    if (z::level.intermissiontime) d.stats[STAT_LAYOUTS]|=LAYOUTS_INTERMISSION;
    if (c.showhelp) d.stats[STAT_LAYOUTS]|=LAYOUTS_HELP;
    if (d.stats[STAT_PICKUP_STRING]) d.stats[STAT_PICKUP_STRING]+=CS_ITEMS-CS_ITEMS_OLD;
    uint32_t owned=0;
    d.stats[STAT_ACTIVE_WHEEL_WEAPON]=d.stats[STAT_ACTIVE_WEAPON]=-1;
    for (int i=0;i<int(weapons.size());i++) {
        if (c.pers.inventory[weapons[i]]) owned|=1u<<i;
        if (c.pers.weapon==&z::itemlist[weapons[i]]) d.stats[STAT_ACTIVE_WEAPON]=i;
        if ((c.newweapon ? c.newweapon : c.pers.weapon)==&z::itemlist[weapons[i]])
            d.stats[STAT_ACTIVE_WHEEL_WEAPON]=i;
    }
    d.stats[STAT_WEAPONS_OWNED_1]=owned;
    d.stats[STAT_WEAPONS_OWNED_2]=owned>>16;
    for (int i=0;i<int(ammo.size());i++)
        G_SetAmmoStat((uint16_t*)&d.stats[STAT_AMMO_INFO_START],i,std::clamp(c.pers.inventory[ammo[i]],0,510));
    for (int i=0;i<int(powerups.size());i++)
        G_SetPowerupStat((uint16_t*)&d.stats[STAT_POWERUP_INFO_START],i,std::clamp(c.pers.inventory[powerups[i]],0,3));
}

static void syncWorld()
{
    api.num_edicts=classic->num_edicts;
    for (int i=0;i<classic->num_edicts;i++) {
        auto *e=classic->edicts+i;
        if (!e->inuse) {
            entities[i].inuse=false;
            continue;
        }
        publish(e);
        if (entities[i].client) playerState(e);
    }
}

static z::cvar_t *variable(cvar_t *v)
{
    if (!v) return nullptr;
    auto &c=variables[v];
    c.name=v->name;
    c.string=v->string;
    c.latched_string=v->latched_string;
    c.flags=v->flags;
    c.modified=v->modified_count;
    c.value=v->value;
    return &c;
}

#define MESSAGE() char text[8192]; va_list args; va_start(args,fmt); \
    vsnprintf(text,sizeof(text),fmt,args); va_end(args)
static void broadcast(int n,const char *fmt,...) { MESSAGE(); engine.Broadcast_Print(print_type_t(n),text); }
static void print(const char *fmt,...) { MESSAGE(); engine.Com_Print(text); }
static void fatal(const char *fmt,...) { MESSAGE(); engine.Com_Error(text); }
static void tell(const z::edict_t *e,int n,const char *fmt,...) { MESSAGE(); engine.Client_Print(modern(e),print_type_t(n),text); }
static void center(const z::edict_t *e,const char *fmt,...) { MESSAGE(); engine.Center_Print(modern(e),text); }
#undef MESSAGE

static z::game_import_t imports()
{
    z::game_import_t g{};
    g.bprintf=broadcast;
    g.dprintf=print;
    g.cprintf=tell;
    g.centerprintf=center;
    g.error=fatal;
    g.sound=[](const z::edict_t *e,int c,int id,float v,float a,float t){
        engine.sound(modern(e),soundchan_t(c),id,v,a,t);
    };
    g.positioned_sound=[](const float *p,const z::edict_t *e,int c,int id,float v,float a,float t){
        engine.positioned_sound(vec(p),modern(e),soundchan_t(c),id,v,a,t);
    };
    g.configstring=[](int n,const char *s){
        engine.configstring(CS_REMAP(n).start/CS_MAX_STRING_LENGTH,s ? s : "");
    };
    g.modelindex=engine.modelindex;
    g.soundindex=engine.soundindex;
    g.imageindex=engine.imageindex;
    g.setmodel=[](z::edict_t *e,const char *s){ link(e,s); };
    g.trace=trace;
    g.pointcontents=[](const float *p){return int(engine.pointcontents(vec(p)));};
    g.inPVS=[](float *a,float *b){return int(engine.inPVS(vec(a),vec(b),true));};
    g.inPHS=[](float *a,float *b){return int(engine.inPHS(vec(a),vec(b),true));};
    g.SetAreaPortalState=[](int i,int open){engine.SetAreaPortalState(i,open);};
    g.AreasConnected=[](int a,int b){return int(engine.AreasConnected(a,b));};
    g.linkentity=[](z::edict_t *e){link(e);};
    g.unlinkentity=[](z::edict_t *e){engine.unlinkentity(modern(e));};
    g.BoxEdicts=[](const float *lo,const float *hi,z::edict_t **list,int count,int type){
        static edict_t *hits[MAX_EDICTS];
        int n=engine.BoxEdicts(vec(lo),vec(hi),hits,std::min(count,int(MAX_EDICTS)),solidity_area_t(type),nullptr,nullptr);
        for (int i=0;i<n;i++) list[i]=old(hits[i]);
        return n;
    };
    g.Pmove=movePlayer;
    g.multicast=[](const float *p,z::multicast_t t){engine.multicast(vec(p),multicast_t(t%3),t>=3);};
    g.unicast=[](const z::edict_t *e,int r){engine.unicast(modern(e),r,0);};
    g.WriteChar=engine.WriteChar;
    g.WriteByte=engine.WriteByte;
    g.WriteShort=engine.WriteShort;
    g.WriteLong=engine.WriteLong;
    g.WriteFloat=engine.WriteFloat;
    g.WriteString=engine.WriteString;
    g.WritePosition=[](const float *p){engine.WritePosition(vec(p));};
    g.WriteDir=[](const float *p){engine.WriteDir(vec(p));};
    g.WriteAngle=engine.WriteAngle;
    g.TagMalloc=[](int size,int tag){return engine.TagMalloc(size,tag);};
    g.TagFree=engine.TagFree;
    g.FreeTags=engine.FreeTags;
    g.cvar=[](const char *n,const char *v,int f){return variable(engine.cvar(n,v,cvar_flags_t(f)));};
    g.cvar_set=[](const char *n,const char *v){return variable(engine.cvar_set(n,v));};
    g.cvar_forceset=[](const char *n,const char *v){return variable(engine.cvar_forceset(n,v));};
    g.argc=engine.argc;
    g.argv=[](int i){return const_cast<char*>(selected && !i ? "use" : engine.argv(i));};
    g.args=[](){return const_cast<char*>(selected ? selected : engine.args());};
    g.AddCommandString=engine.AddCommandString;
    g.DebugGraph=engine.DebugGraph;
    return g;
}

static std::vector<unsigned char> stream;
static size_t cursor;
extern "C" size_t Z_Write(const void *src,size_t bytes,size_t count,FILE *)
{
    auto p=static_cast<const unsigned char*>(src);
    stream.insert(stream.end(),p,p+bytes*count);
    return count;
}

extern "C" size_t Z_Read(void *dst,size_t bytes,size_t count,FILE *)
{
    if (count && bytes>(stream.size()-cursor)/count) return 0;
    memcpy(dst,stream.data()+cursor,bytes*count);
    cursor+=bytes*count;
    return count;
}

static char *save(bool level,bool flag,size_t *size)
{
    stream.clear();
    if (level) {
        // A transition snapshot belongs to the map. Players must enter through
        // the named spawn point, not through the previous exit trigger.
        std::array<int,MAX_CLIENTS> active{};
        if (flag) for (size_t i=0;i<clients.size();i++) {
            active[i]=classic->edicts[i+1].inuse;
            classic->edicts[i+1].inuse=false;
        }
        classic->WriteLevel("level");
        if (flag) for (size_t i=0;i<clients.size();i++)
            classic->edicts[i+1].inuse=active[i];
    } else classic->WriteGame("game",flag);
    const char *prefix=level ? "{\"zaero_level_v1\":\"" : "{\"zaero_game_v1\":\"";
    *size=strlen(prefix)+stream.size()*2+2;
    char *result=(char*)engine.TagMalloc(*size+1,765);
    strcpy(result,prefix);
    char *p=result+strlen(prefix);
    constexpr char digits[]="0123456789abcdef";
    for (auto v:stream) {
        *p++=digits[v>>4];
        *p++=digits[v&15];
    }
    strcpy(p,"\"}");
    return result;
}

static void load(bool level,const char *json)
{
    const char *prefix=level ? "{\"zaero_level_v1\":\"" : "{\"zaero_game_v1\":\"";
    if (strncmp(json,prefix,strlen(prefix))) {
        engine.Com_Error("Not a Zaero Enhanced v1 save");
        return;
    }
    auto digit=[](char c)->int{
        if (c>='0' && c<='9') return c-'0';
        if (c>='a' && c<='f') return c-'a'+10;
        return -1;
    };
    stream.clear();
    cursor=0;
    auto *p=json+strlen(prefix);
    while (*p!='"') {
        if (digit(*p)<0 || digit(p[1])<0 || stream.size()>=64*1024*1024) {
            engine.Com_Error("Malformed Zaero save");
            return;
        }
        stream.push_back(digit(*p)*16+digit(p[1]));
        p+=2;
    }
    if (p[1]!='}') { engine.Com_Error("Incomplete Zaero save"); return; }
    if (level) {
        for (auto &e:entities) if (e.linked) engine.unlinkentity(&e);
        std::fill(entities.begin(),entities.end(),edict_t{});
        classic->ReadLevel("level");
        syncWorld();
    } else {
        classic->ReadGame("game");
        api.num_edicts=classic->num_edicts;
    }
}

static const char *fixes(const char *map,const char *text)
{
#include "fixes.inc"
    return text;
}

static void spawn(const char *map,const char *text,const char *start)
{
    elapsed=0;
    surfaces.clear();
    std::fill(entities.begin(),entities.end(),edict_t{});
    std::fill(clients.begin(),clients.end(),gclient_t{});
    std::string source=fixes(map,text);
    classic->num_edicts=clients.size()+1;
    classic->SpawnEntities(map,source.data(),start ? start : "");
    // Hide trigger-spawned walkers before neighbours perform their initial
    // floor traces. Some maps place both monsters in the same space.
    for (int i=1;i<classic->num_edicts;i++) {
        auto &e=classic->edicts[i];
        if (e.inuse && e.think==z::walkmonster_start_go && (e.spawnflags&2)) {
            e.solid=z::SOLID_NOT;
            e.svflags|=SVF_NOCLIENT;
            link(&e);
        }
    }
    setupWheel();
    syncWorld();
    print("Zaero Enhanced: %s, %u edicts, %zu weapons\n",map,api.num_edicts,weapons.size());
}

static void think(edict_t *e,usercmd_t *cmd)
{
    command=*cmd;
    z::usercmd_t c{};
    c.msec=cmd->msec;
    c.buttons=cmd->buttons;
    c.forwardmove=cmd->forwardmove;
    c.sidemove=cmd->sidemove;
    c.upmove=(cmd->buttons&BUTTON_JUMP) ? 400 : (cmd->buttons&BUTTON_CROUCH) ? -400 : 0;
    for (int i=0;i<3;i++) c.angles[i]=int(cmd->angles[i]*(65536.f/360));
    c.lightlevel=128;
    old(e)->client->ping=e->client->ping;
    classic->ClientThink(old(e),&c);
}

static void run(bool)
{
    // User commands and Pmove run at Enhanced frequency. The original game
    // advances in deciseconds, including frame tables, timers and movers.
    elapsed+=engine.frame_time_ms;
    while (elapsed>=100) {
        elapsed-=100;
        for (auto &v:variables) variable(v.first);
        classic->RunFrame();
    }
    syncWorld();
}

static void clientCommand(edict_t *e)
{
    auto cmd=engine.argv(0);
    if ((!_stricmp(cmd,"use") || !_stricmp(cmd,"use_only")) &&
        !_stricmp(engine.args(),"compass")) {
        if (!old(e)->client->zCameraTrack) z::Cmd_Help_f(old(e));
        return;
    }
    if (!_stricmp(cmd,"use_only")) selected=engine.args();
    if (!_stricmp(cmd,"use_index") || !_stricmp(cmd,"use_index_only")) {
        int i=atoi(engine.argv(1));
        if (i<=0 || i>=z::itemlist_len) return;
        selected=z::itemlist[i].pickup_name;
    }
    classic->ClientCommand(old(e));
    selected=nullptr;
}

Q2GAME_API game_export_t *GetGameAPI(game_import_t *in)
{
    engine=*in;
    auto g=imports();
    classic=z::ZaeroAPI(&g);
    api={};
    api.apiversion=GAME_API_VERSION;
    api.PreInit=[](){
        engine.cvar("maxclients","4",CVAR_SERVERINFO|CVAR_LATCH);
        engine.cvar("deathmatch","0",CVAR_LATCH);
        engine.cvar("coop","0",CVAR_LATCH);
    };
    api.Init=[](){
        classic->Init();
        if (classic->max_edicts>int(MAX_EDICTS) || z::game.maxclients>int(MAX_CLIENTS))
            engine.Com_Error("Zaero entity limit exceeded");
        entities.resize(classic->max_edicts);
        clients.resize(z::game.maxclients);
        api.edicts=entities.data();
        api.edict_size=sizeof(edict_t);
        api.max_edicts=entities.size();
        api.num_edicts=classic->num_edicts;
    };
    api.Shutdown=[](){
        classic->Shutdown();
        variables.clear();
        entities.clear();
        clients.clear();
    };
    api.SpawnEntities=spawn;
    api.WriteGameJson=[](bool a,size_t *s){return save(false,a,s);};
    api.WriteLevelJson=[](bool transition,size_t *s){return save(true,transition,s);};
    api.ReadGameJson=[](const char *s){load(false,s);};
    api.ReadLevelJson=[](const char *s){load(true,s);};
    api.CanSave=[](){return !z::level.intermissiontime && classic->edicts[1].health>0;};
    api.ClientChooseSlot=[](const char*,const char*,bool,edict_t **ignore,size_t count,bool)->edict_t*{
        for (size_t i=1;i<=clients.size();i++) {
            auto *e=&entities[i];
            if (count && std::find(ignore,ignore+count,e)!=ignore+count) continue;
            if (!e->inuse || !old(e)->client || !old(e)->client->pers.connected) return e;
        }
        return nullptr;
    };
    api.ClientConnect=[](edict_t *e,char *info,const char*,bool){
        bool ok=classic->ClientConnect(old(e),info);
        if (ok) publish(old(e));
        return ok;
    };
    api.ClientBegin=[](edict_t *e){classic->ClientBegin(old(e));syncWorld();};
    api.ClientUserinfoChanged=[](edict_t *e,const char *info){
        char s[4096]{};
        Q_strlcpy(s,info,sizeof(s));
        classic->ClientUserinfoChanged(old(e),s);
    };
    api.ClientDisconnect=[](edict_t *e){classic->ClientDisconnect(old(e));publish(old(e));};
    api.ClientCommand=clientCommand;
    api.ClientThink=think;
    api.RunFrame=run;
    api.PrepFrame=[](){
        api.server_flags=z::level.intermissiontime ? SERVER_FLAG_INTERMISSION : SERVER_FLAGS_NONE;
        for (uint32_t i=0;i<api.num_edicts;i++) {
            entities[i].s.event=EV_NONE;
            classic->edicts[i].s.event=0;
        }
    };
    api.ServerCommand=classic->ServerCommand;
    api.Pmove=Pmove;
    api.GetExtension=[](const char*)->void*{return nullptr;};
    api.Entity_IsVisibleToPlayer=[](edict_t*,edict_t*){return true;};
    api.GetShadowLightData=[](int)->const shadow_light_data_t*{return nullptr;};
    api.Bot_GetItemID=[](const char *name){
        auto *it=z::FindItemByClassname(name);
        return it ? int(it-z::itemlist) : -1;
    };
    return &api;
}
