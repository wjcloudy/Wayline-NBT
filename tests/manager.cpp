// Feed the bridge lines from the official verifier back into the same
// Manager's compatibility and run-time grant checks. No vehicle connection.
#include "nbt/bridge.h"
#include <cassert>
#include <initializer_list>
#include <cstdio>
#include <cstring>

int main(int argc,char** argv){
    if(argc!=2)return 2;
    bool core=!strcmp(argv[1],"core");
    char data[4096]={};
    size_t n=fread(data,1,sizeof(data)-1,stdin);
    assert(n>0&&n<sizeof(data)-1);
    char *p=strstr(data,"\nbridge=");
    assert(p);
    ++p;
    nbt_bridge_requirement need{};
    assert(!nbt_bridge_requirement_parse(&p,"",&need));
    nbt_bridge_provider provider{};
    nbt_bridge_current(&provider);
    assert(provider.count>0);
    nbt_bridge_version grant{};
    char error[256]={};
    int result=nbt_bridge_check(&need,&provider,nullptr,&grant,error,sizeof(error));
    assert(need.major==1&&need.minor==(core?23:26));
    if(provider.versions[0].minor<need.minor){
        assert(result&&error[0]);
        printf("PASS incompatible edition declined, %s\n",error);
        return 0;
    }
    assert(!result);
    for(auto name:{"show","controller","runner","files","service","companion","car-data"})
        assert(nbt_bridge_cap_has(grant.caps,name));
    assert(bool(nbt_bridge_cap_has(grant.caps,"diag"))==!core);
    printf("PASS bridge %u.%u grants %s\n",grant.major,grant.minor,grant.caps);
    assert(!nbt_bridge_check(&need,&provider,"show,controller,runner",&grant,error,sizeof(error)));
    assert(!nbt_bridge_cap_has(grant.caps,"diag")&&!nbt_bridge_cap_has(grant.caps,"files"));
    assert(nbt_bridge_check(&need,&provider,"show,runner",&grant,error,sizeof(error)));
    puts("PASS missing optional channels tolerated, missing controller refused");
}
