void testAccess() {
    using namespace accessMock;
    using houseMock::character;
    Vec savedHere=here;
    auto logger=api.log;
    api.log=nullptr;
    uint64_t t=1000;
    for(size_t i=0;i<homeCount;++i) {
        lento::Residents residents;
        residents.reset(t);
        Portfolio p;
        for(auto who:{0x072B3FF4u,0xD058819Fu}) {
            character=who;
            here=homes[i].door;
            assert(lento::lots[i].contains(here));
            int before=offenses;
            p.own[i]=false;
            residents.step(t+=4000,p);
            assert(before==offenses);
            p.own[i]=true;
            crimeMask=0;
            residents.step(t+=4000,p);
            assert(crimeMask==31 && offenses==before+5);
            here=homes[i].inside;
            residents.step(t+=16,p);residents.step(t+=16,p);
            assert(offenses==before+15);
            here.z+=22;residents.step(t+=16,p);
            here=homes[i].inside;here.x+=185;residents.step(t+=16,p);
            here=homes[i].inside;character=7;residents.step(t+=1000,p);
            character=who;mission=true;residents.step(t+=1000,p);mission=false;
            assert(offenses==before+15);
        }
        p.own[i]=false;
        here=homes[i].inside;
        residents.step(t+=1000,p);
        assert(!held);
        residents.reset(t);
        // Exercise every mapped door by registering only that ID.
        size_t checked=0;
        for(const auto& door:doors) if(door.home==i) {
            const int u=unlocks,rel=releases;
            registered=door.id;locked=true;
            here=door.exact?door.position:homes[i].inside;
            residents.step(t+=2000,p);
            assert(!held && unlocks==u);
            p.own[i]=true;
            fail=true;residents.step(t+=1000,p);fail=false;
            assert(!held && unlocks==u);
            locked=false;residents.step(t+=1000,p);assert(!held);locked=true;
            residents.step(t+=1000,p);residents.step(t+=500,p);
            assert(held && !locked && unlocks==u+1);
            here.x+=450;residents.step(t+=1000,p);
            assert(!held && locked && releases==rel+1);
            p.own[i]=false;
            ++checked;
        }
        assert(checked);
    }
    lento::Residents owners;
    Portfolio flat;flat.own[0]=true;
    registered=apt;here=homes[0].door;
    const int before=offenses;
    here.z+=3.f;owners.step(t+=2000,flat);
    assert(!held && before==offenses);
    here.z-=3.f;owners.step(t+=2000,flat);
    assert(held && before+5==offenses);
    wanted=true;owners.step(t+=1000,flat);wanted=false;
    assert(held && !locked && before+5==offenses);
    owners.reset(t);assert(!held);
    registered=0;character=0x072B3FF4;here=savedHere;
    api.log=logger;
    printf("PASS: shared access for both characters at %zu lots and %zu door IDs, unrelated floors and missions excluded\n",
           homeCount,std::size(doors));
}
void testLivingRoom() {
    using namespace accessMock;
    const auto before=seconds;
    const auto deeds=save;
    const int paid=charges;
    houseMock::character=0xD058819F;
    here=lento::bed;step(0,4000);assert(activePrompt && promptLabel=="SLEEP IN BED");
    step('A');assert(words.find("8 hours")!=std::string::npos);
    step('D');step('A');finishNight();
    assert(seconds==before+8*3600 && save==deeds && charges==paid);
    auto open=[](Vec point){
        here=point;step(0,450);
        assert(activePrompt && promptLabel=="USE LIVING ROOM");
        step('A');assert(words.find("Watch TV")!=std::string::npos && words.find("Play Joystation")!=std::string::npos);
    };
    open(lento::seat);step('A');step();
    assert(pose==0xDCB81ADD && words.find("Stand up")!=std::string::npos);
    step('B');assert(!pose && clears==1);
    open(lento::seat);step('A');step();pose=123;step();assert(pose==123 && clears==1);pose=0;
    open(lento::seat);step('D');step('A');loading=1;step();
    assert(tvOpen && !plays && pose==0xA16BAC02);
    loading=2;step();assert(plays==1 && draws==1 && chan==0xe86df2a0);
    step('R');assert(plays==2 && chan==0xaa8f64fc && stops==1 && freed==1);
    step('L');step('L');assert(plays==4 && chan==0x6a56b1a1);
    step('!');assert(!tvOpen && !pose && stops==4 && freed==4);
    open(lento::tv);step('D');step('A');loading=1;step(0,8100);
    assert(!tvOpen && freed==5 && stops==4 && !pose);loading=2;
    open(lento::tv);step('D');fail=true;step('A');fail=false;assert(!tvOpen && freed==5);
    houseMock::character=0x072B3FF4;
    open(lento::console);step('U');step('A');step();
    assert(words.find("TIDE RUN")!=std::string::npos);
    step('A');step('R');step('E');assert(words.find("TIDE RUN")==std::string::npos);
    open(lento::seat);step('D');step('A');step();mission=true;step();mission=false;
    assert(!pose && !playing && !tvOpen && save==deeds && charges==paid);
    puts("PASS: bed, couch, TV slot zero, tuning, exit, timeout, interruption, Joystation and no extra charge");
}
