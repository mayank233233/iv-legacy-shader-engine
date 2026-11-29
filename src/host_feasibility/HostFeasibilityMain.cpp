#include "HarnessTypes.h"
#include <iostream>
#include <vector>

static void Usage() {
    std::cout<<"HostFeasibility.exe [--probe] [--vm-test] [--output <directory>] [--help]\n"
             <<"Default: read-only process/OS/VA probe. --vm-test enables bounded reserve/commit/decommit tests.\n";
}
int main(int argc,char** argv) {
    std::string output=".";
    bool help=false, probe=true, vmTest=false;
    for(int i=1;i<argc;++i) {
        std::string a=argv[i];
        if(a=="--help" || a=="-h") help=true;
        else if(a=="--probe") probe=true;\n        else if(a=="--vm-test") vmTest=true;
        else if(a=="--output") {
            if(i+1>=argc || argv[i+1][0]=='-') { std::cerr<<"ERROR: --output requires a directory.\n"; return 2; }
            output=argv[++i];
        } else {
            std::cerr<<"ERROR: unknown or not-yet-implemented option: "<<a<<"\n";
            Usage(); return 2;
        }
    }
    if(help) { Usage(); return 0; }
    (void)probe;
    ProbeData data;
    std::vector<TestResult> results;
    bool ok=CollectProbe(data,results);
    std::string error;
    if(!WriteReports(output,data,results,error)) {
        std::cerr<<"ERROR: "<<error<<"\n"; return 3;
    }
    std::cout<<"Probe "<<(ok?"completed":"completed with failures")
             <<". Reports: "<<output<<"\\HostFeasibilityReport.{json,txt}\n";
    return ok?0:1;
}
