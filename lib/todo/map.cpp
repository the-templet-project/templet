#include "wal.hpp"
#include "map.hpp"
#include "opt.hpp"

#include <iostream>

const int NUM_PROC = 2;
const int SIZE = 1;    

int main()
{
    templet::memwal wal;
    templet::fork fork(NUM_PROC);

    fork([&](unsigned pid){

        templet::map map(wal);

        std::vector<int> N; // for master
        std::vector<int> NxN;

        int n; // for workers
        int nxn;

        if(pid==0){// in master 'process'
            N.resize(SIZE); NxN.resize(SIZE);
            for(int i=0; i<SIZE; i++) N[i]=i+1;
            map.init(SIZE);
        }
        
        map(
            [&](unsigned size){
                n = 0; nxn = 0;         
            },
            [&](unsigned iter){ 
                nxn = n * n;
                templet::fork::delay(1.0);//simulate workload
            },
            [&](unsigned iter, std::ostream& out, bool mapped) {
                if(!mapped) out << N[iter];
                else out << nxn;
            },
            [&](unsigned iter, std::istream& in, bool mapped) {
                if(!mapped) in >> n;
                else in >> NxN[iter];
            }
        );
    
        if(pid==0){// in master 'process'
            for(int i=0;i<SIZE;i++)
                std::cout<<N[i]<<"*"<<N[i]<<"="<<NxN[i]<<std::endl;
            
            templet::walout wout(wal);
            wout(std::cout);
        }
        std::cout << "process #" << pid << " finished" << std::endl;             
    });

    std::cout << "Duration with " << NUM_PROC << 
        " thread(s) is " << fork.duration() << " seconds." << std::endl;
}
