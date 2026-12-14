#include "wal.hpp"
#include "map.hpp"
#include "opt.hpp"

#include <iostream>

const int NUM_PROC = 10;
const int SIZE = 20;    

int main()
{
    templet::memwal wal;
    templet::fork fork(NUM_PROC);

    fork([&](unsigned pid){

        templet::map map(wal);

        std::vector<int> N;
        std::vector<int> NxN;

        if(pid==0){// in master 'process'
            N.resize(SIZE); NxN.resize(SIZE);
            for(int i=0; i<SIZE; i++) N[i]=i+1;
            map.init(SIZE);
        }
        
        map(
            [&](unsigned size){// in worker 'processes'
                N.resize(SIZE); NxN.resize(SIZE);        
            },
            [&](unsigned iter){ // in worker 'processes'
                NxN[iter] = N[iter] * N[iter];
                templet::fork::delay(1.0);//simulate workload
            },
            [&](unsigned iter, std::ostream& out, bool mapped) {
                if(!mapped) out << N[iter]; // in master 'process' 
                else out << NxN[iter];      // in worker 'processes' after each 'map'
            },
            [&](unsigned iter, std::istream& in, bool mapped) {
                if(!mapped) in >> N[iter];  // in worker 'processes' befor all 'map'
                else in >> NxN[iter];       // in master 'process'
            }
        );
        
        if(pid==0){// in master 'process'
            for(int i=0;i<SIZE;i++){
                std::cout<<N[i]<<"*"<<N[i]<<"="<<NxN[i]<<std::endl;
                if(SIZE>6 && i==3) break;
            }
            if(SIZE>6){
                std::cout << "..." << std::endl;
                std::cout<<N[SIZE-1]<<"*"<<N[SIZE-1]<<"="<<NxN[SIZE-1]<<std::endl;
            }
        }
    });

    std::cout << "Duration with " << NUM_PROC << 
        " thread(s) is " << fork.duration() << " seconds." << std::endl;
}
