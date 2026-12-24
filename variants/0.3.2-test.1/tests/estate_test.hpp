#pragma once
#include "residents.hpp"

inline void testEstate() {
    using ks::lento::Ownership;
    using ks::lento::jason;
    using ks::lento::lucia;
    using ks::lento::share;

    // An unrelated owner occupies the first slot. Every write checks that
    // the target record still belongs to the original story generation.
    struct RegistryMock {
        Ownership data{};
        uint32_t reject=0;
        bool rejectActivation=false;
        int reads=0,failAt=0,replaceAt=0,adds=0,removes=0,toggles=0;
        RegistryMock() {
            data.table=100;data.row=200;data.present=1;data.guid={1,2,3,4};
            data.owners[data.size++]=0x11223344u;
        }
        bool read(Ownership& out) {
            ++reads;
            if(reads==failAt) return false;
            if(reads==replaceAt) ++data.guid[3]; // same row reused after a load
            out=data;
            return true;
        }
        void owner(uint32_t who,bool add) {
            assert(data.guid[3]==4 && (who==jason || who==lucia));
            assert(data.contains(who)!=add);
            if(add) {
                ++adds;
                if(who==reject) return;
                assert(data.size<data.owners.size());
                data.owners[data.size++]=who;
            } else {
                ++removes;
                auto end=data.owners.begin()+data.size;
                auto pos=std::find(data.owners.begin(),end,who);
                assert(pos!=end);
                std::move(pos+1,end,pos);
                data.owners[--data.size]=0;
            }
        }
        void activate(bool active) {
            assert(data.guid[3]==4 && active!=data.active);
            ++toggles;
            if(!rejectActivation) data.active=active;
        }
        void unchanged(const Ownership& before) const {
            assert(data.same(before) && data.active==before.active);
            assert(data.size==before.size && data.owners==before.owners);
        }
    };

    // Both missing, either missing, or both already present. Activation is
    // independent of whether the two names already occur in the registry.
    for(unsigned mask=0;mask<8;++mask) {
        RegistryMock mock;
        if(mask&1) mock.data.owners[mock.data.size++]=jason;
        if(mask&2) mock.data.owners[mock.data.size++]=lucia;
        mock.data.active=(mask&4)!=0;
        const auto before=mock.data;
        assert(share(mock) && mock.data.shared());
        assert(mock.data.size==3 && mock.data.same(before));
        assert(std::equal(before.owners.begin(),before.owners.begin()+before.size,mock.data.owners.begin()));
        const auto after=mock.data;
        assert(share(mock));
        mock.unchanged(after);
        assert(mock.adds==3-int(before.size) && !mock.removes && mock.toggles==int(!before.active));
    }
    {
        RegistryMock mock;
        mock.data.active=true;
        mock.reject=lucia;
        const auto before=mock.data;
        assert(!share(mock) && mock.adds==2 && mock.removes==1 && !mock.toggles);
        mock.unchanged(before);
    }
    for(uint32_t existing:{0u,jason,lucia}) {
        RegistryMock mock;
        if(existing) mock.data.owners[mock.data.size++]=existing;
        mock.rejectActivation=true;
        const auto before=mock.data;
        assert(!share(mock) && mock.toggles==1);
        assert(mock.adds==3-int(before.size) && mock.removes==mock.adds);
        mock.unchanged(before);
    }
    for(int readNumber:{1,2,3,4}) {
        RegistryMock mock;
        mock.failAt=readNumber;
        const auto before=mock.data;
        assert(!share(mock));
        mock.unchanged(before);
        assert(mock.adds==mock.removes && mock.adds==std::min(readNumber-1,2));
        assert(mock.toggles==(readNumber==4?2:0));
    }
    {
        RegistryMock mock;
        mock.replaceAt=2;
        assert(!share(mock));
        assert(mock.adds==1 && !mock.removes && !mock.toggles);
        assert(mock.data.guid[3]==5 && mock.data.size==2 && mock.data.contains(jason));
    }
    {
        RegistryMock mock;
        while(mock.data.size+1<mock.data.owners.size()) {
            mock.data.owners[mock.data.size]=uint32_t(mock.data.size);
            ++mock.data.size;
        }
        const auto before=mock.data;
        assert(!share(mock) && !mock.adds && !mock.removes && !mock.toggles);
        mock.unchanged(before);
    }
}
