#pragma once

// Included after ledgerTests() in game.cpp. Use its simulated bank and story
// records without advancing the shared Session or changing the next test.
void testDeeds() {
    static_assert(homeCount==13);
    const auto originalSave=save;
    const auto originalGeneration=generation;
    const auto originalBank=bankCash,originalWallet=localCash;
    const int originalCharges=charges,originalRoutes=waypoints;
    const bool originalReadable=readable,originalFailure=failDeed,originalSwap=swapOnCharge;
    readable=true;failDeed=swapOnCharge=false;
    ++generation;save.clear();charges=waypoints=0;
    int64_t balance=0;
    for(const auto& h:homes) {
        assert(h.cost>0 && *h.id && *h.name && *h.area && *h.kind);
        assert(world_detail::finite(h.door) && world_detail::finite(h.inside));
        balance+=h.cost;
    }
    // Keep enough for a second copy of every home. A duplicate must be
    // rejected because of the deed, even with ample money in the bank.
    const int64_t reserve=balance;
    balance+=reserve;
    bankCash=balance;
    Ledger deeds;
    Listings app;
    Keys accept{},next{};
    accept.select=true;next.down=true;
    assert(deeds.sync());
    auto settings=deeds.book;
    settings.hideHotels=true;
    for(auto& point:settings.desks) point.y+=1.f;
    assert(deeds.store(settings));
    std::string firstSlot;
    std::array<Vec,homeCount> beds{};
    auto route=[&](size_t i) {
        assert(app.move(accept)==Action::Route && app.id()==i);
        assert(waypoint(homes[app.id()].door));
    };
    // Deliberately change both the For sale and My homes indices each time.
    for(size_t n=0;n<homeCount;++n) {
        const size_t i=(7*n+lentoIndex)%homeCount;
        app.list(deeds.book,false,true);
        assert(app.count==homeCount-n && !deeds.book.own[i]);
        for(size_t t=0;t<app.count && app.id()!=i;++t) app.move(next);
        assert(app.id()==i && app.move(accept)==Action::None && app.page==Page::Detail);
        route(i);
        app.move(next);app.move(accept);
        assert(app.page==Page::Confirm && app.choice==0);
        app.move(next);
        assert(app.move(accept)==Action::Buy && app.id()==i);
        assert(deeds.purchase(app.id()));
        balance-=homes[i].cost;
        assert(charges==int(n+1) && bankCash==balance && localCash==originalWallet);
        assert(deeds.book.own[i] && !deeds.purchase(i) && charges==int(n+1));
        app.received(deeds.book,i);
        assert(app.page==Page::Deed && app.mine && app.id()==i && app.count==n+1);
        route(i);
        assert(app.page==Page::Detail && app.mine);
        app.move(next);
        assert(app.move(accept)==Action::Bed && app.id()==i);
        auto changed=deeds.book;
        assert(within(changed.beds[i],homes[i].inside,0.f,0.f));
        beds[i]=homes[i].inside;
        beds[i].x+=.25f*float(i+1);
        assert(changed.validBed(i,beds[i]));
        changed.beds[i]=beds[i];
        assert(deeds.store(changed));
        if(!n) firstSlot=save;
    }
    assert(bankCash==reserve && save.size()==offsetof(Snapshot,rows)+(homeCount+hotelCount)*sizeof(Record));
    const auto fullSlot=save;
    ++generation;
    Ledger loaded;
    assert(loaded.sync() && loaded.book.hideHotels);
    for(size_t i=0;i<hotelCount;++i)
        assert(within(loaded.book.desks[i],settings.desks[i],0.f,0.f));
    app.list(loaded.book,false,true);
    assert(!app.count && app.move(accept)==Action::None && app.page==Page::Browse);
    app.list(loaded.book,true,false); // An unavailable sale must not hide an existing deed.
    assert(app.count==homeCount);
    for(size_t i=0;i<homeCount;++i) {
        assert(loaded.book.own[i] && !loaded.purchase(i));
        assert(within(loaded.book.beds[i],beds[i],0.f,0.f));
        assert(app.id()==i && app.move(accept)==Action::None);
        route(i);
        app.move(next);
        assert(app.move(accept)==Action::Bed);
        Keys backKey{};backKey.back=true;
        app.move(backKey);app.move(next);
    }
    assert(waypoints==int(3*homeCount) && save==fullSlot);
    save=firstSlot;++generation;
    assert(loaded.sync());
    app.list(loaded.book,true);
    assert(app.count==1 && app.id()==lentoIndex);
    app.list(loaded.book,false,true);
    assert(app.count==homeCount-1);
    for(size_t i=0;i<homeCount;++i) {
        assert(loaded.book.own[i]==(i==lentoIndex));
        assert(within(loaded.book.beds[i],i==lentoIndex?beds[i]:homes[i].inside,0.f,0.f));
    }
    save.clear();++generation;
    assert(loaded.sync() && !loaded.book.hideHotels);
    app.list(loaded.book,false,true);
    assert(app.count==homeCount && save.empty());
    save=fullSlot;++generation;
    assert(loaded.sync() && loaded.book.own==deeds.book.own && save==fullSlot);
    assert(charges==int(homeCount) && bankCash==reserve && localCash==originalWallet);

    generation=originalGeneration;save=originalSave;
    bankCash=originalBank;localCash=originalWallet;
    charges=originalCharges;waypoints=originalRoutes;
    readable=originalReadable;failDeed=originalFailure;swapOnCharge=originalSwap;
    puts("PASS: all 13 sales, exact charges, duplicate protection, directions, rest points and independent saves");
}
