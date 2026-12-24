// SPDX-License-Identifier: GPL-3.0-or-later
{
    auto edges=ini;
    edges.read=[](void*,uint32_t layer,const char* id,const char* key,char* buf,uint32_t cap)->int32_t {
        const char* value="";
        if (layer==YR_INI_RULES) {
            if (!strcmp(key,"AttachmentTypes")) value="A,B";
            if (!strcmp(key,"TechnoType")) value="AA";
            if (!strcmp(key,"FLH")) value=!strcmp(id,"A") ? "1,2,3" : "1,2,32768";
            if (!strcmp(key,"InheritOwner") || !strcmp(key,"InheritDestruction") ||
                !strcmp(key,"InheritCommands") || !strcmp(key,"RespawnAtCreation")) value="no";
            if (!strcmp(key,"InheritTarget") || !strcmp(key,"InheritTarget.Force") ||
                !strcmp(key,"InheritExperience") || !strcmp(key,"AircraftCarrier")) value="yes";
            if (!strcmp(key,"ParentDetachmentMission")) value="Guard";
            if (!strcmp(key,"ParentDestructionMission")) value="Hunt";
            if (!strcmp(key,"DestructionWeapon.Parent")) value="Explosion";
            if (!strcmp(key,"RespawnDelay")) value="0";
            if (!strcmp(key,"NumberOfDocks")) value=!strcmp(id,"Large") ? "65":"64";
            if (!strcmp(key,"AircraftDockingDir")) value="255";
            if (!strcmp(key,"AircraftCarrier.Payloads")) value="JET,AA";
            if (!strcmp(key,"AircraftCarrier.PayloadsNum")) value="63,1";
            if (!strcmp(key,"ExtendedAircraftMissions") && !strcmp(id,"General")) value="yes";
            if (!strcmp(key,"ExtendedAircraftMissions.UnlandDamage")) value="3";
        } else if (layer==YR_INI_MAP) {
            if (!strcmp(key,"FLH")) value="40,50,";
            if (!strcmp(key,"AircraftDockingDir63")) value="0";
            if (!strcmp(key,"ExtendedAircraftMissions") && !strcmp(id,"T")) value="no";
            if (!strcmp(key,"ExtendedAircraftMissions.EarlyDescend")) value="yes";
        }
        return std::snprintf(buf,cap,"%s",value);
    };
    in.config=&edges;
    Verify(bind(YR_PLAN_PART,part,0) && !part.owner && !part.destroy && !part.initial &&
        !part.commands && part.target && part.force && part.experience && !part.delay &&
        part.forward==1 && part.left==2 && part.height==3 &&
        !strcmp(part.detach_mission,"Guard") && !strcmp(part.destroy_mission,"Hunt") &&
        !strcmp(part.on_parent,"Explosion"),"attachment inheritance and independent exit missions");
    Verify(!bind(YR_PLAN_PART,part,1) && !bind(YR_PLAN_PART,part,-1) && part.height==3,
        "invalid part never overwrites the previous complete plan");
    Verify(bind(YR_PLAN_FLIGHT,flight) && !flight.extended && !flight.smooth && !flight.scramble &&
        !flight.rear && flight.descend && flight.damage==3,"explicit flight override after global disable");
    Verify(bind(YR_PLAN_DECK,deck) && deck.count==64 && bind(YR_PLAN_BAY,bay,62) &&
        !strcmp(bay.aircraft,"JET") && bay.facing==255 && bind(YR_PLAN_BAY,bay,63) &&
        !strcmp(bay.aircraft,"AA") && !bay.facing && !bind(YR_PLAN_BAY,bay,64),"last bay override");
    in.type="Large";
    Verify(!bind(YR_PLAN_DECK,deck) && deck.count==64,"deck limit leaves output intact");
    in.type="T";in.config=&ini;
    struct ManifestInput { const char* names=nullptr;int blankReads=0; } input;
    auto attachment=ini;
    attachment.context=&input;
    attachment.read=[](void* user,uint32_t layer,const char* id,const char* key,char* buf,uint32_t cap)->int32_t {
        auto& data=*static_cast<ManifestInput*>(user);
        const char* v="";
        if (!strcmp(key,"AttachmentTypes")) v=layer==YR_INI_RULES ? "A,B" : data.names;
        else if (layer==YR_INI_RULES && !strcmp(key,"TechnoType")) {
            if (!strcmp(id,"A")) v="GUN";
            else if (!strcmp(id,"B")) v="JET";
            else if (!strcmp(id,"C")) v="<none>";
            else {++data.blankReads;v="INVALID";}
        }
        return std::snprintf(buf,cap,"%s",v);
    };
    in.config=&attachment;
    input.names=" <none> ";
    Verify(bind(YR_PLAN_PARTS,parts) && !parts.count && !bind(YR_PLAN_PART,part,0) && !input.blankReads,
        "N002 explicit map clear must not query a placeholder child");
    input.names="A,none, B, <None>,A";
    Verify(bind(YR_PLAN_PARTS,parts) && parts.count==3 && bind(YR_PLAN_PART,part,1) &&
        !strcmp(part.type,"JET") && bind(YR_PLAN_PART,part,2) && !strcmp(part.type,"GUN") &&
        !bind(YR_PLAN_PART,part,3) && !input.blankReads,"X098 count and slots agree after blank removal");
    input.names="C";
    Verify(!bind(YR_PLAN_PART,part,0) && !strcmp(part.type,"GUN"),"X098 missing child preserves prior complete reply");
    constexpr char sixteen[]="A,A,A,A,A,A,A,A,A,A,A,A,A,A,A,A";
    const auto half=std::string(sixteen)+","+sixteen;
    const auto full=half+","+half;
    input.names=full.c_str();
    Verify(bind(YR_PLAN_PARTS,parts) && parts.count==64 && bind(YR_PLAN_PART,part,63) &&
        !strcmp(part.type,"GUN") && !bind(YR_PLAN_PART,part,64),"N002 last valid attachment slot");
    const auto tooMany=full+",B";
    input.names=tooMany.c_str();
    Verify(!bind(YR_PLAN_PARTS,parts) && parts.count==64,"N002 reject oversized list without partial count");
    input.names="B";
    Verify(bind(YR_PLAN_PARTS,parts) && parts.count==1 && !bind(YR_PLAN_PART,part,1) &&
        bind(YR_PLAN_PART,part,0) && !strcmp(part.type,"JET"),"X098 shorter map never borrows a rules slot");
    in.config=&ini;
}
