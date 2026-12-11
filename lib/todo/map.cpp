#include "wal.hpp"
#include "map.hpp"
#include "opt.hpp"

#include <iostream>

const int NUM_PROC = 5;
const int SIZE = 5;    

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

        //N.resize(SIZE); NxN.resize(SIZE);//////////
        
        map(
            [&](unsigned size){
                // in worker 'process'
                if(pid!=0){
                    std::cout << "process #" << pid << " got size=" << size << std::endl;
                    N.resize(size); NxN.resize(size);
                } 
            },
            [&](unsigned iter){ 
                NxN[iter] = N[iter]*N[iter];
                templet::fork::delay(1.0);//simulate workload
            },
            [&](unsigned iter, std::ostream& out, bool mapped) {
                if(!mapped) out << N[iter];
                else out << NxN[iter];
            },
            [&](unsigned iter, std::istream& in, bool mapped) {
                if(!mapped) in >> N[iter];
                else in >> NxN[iter];
            }
        );
    
        if(pid==0){// in master 'process'
            for(int i=0;i<SIZE;i++)
                std::cout << N[i] <<"^2 = " << NxN[i] << std::endl;
            
            templet::walout wout(wal);
            wout(std::cout);
        }
        std::cout << "process #" << pid << " finished" << std::endl;             
    });

    std::cout << "Duration with " << NUM_PROC << 
        " thread(s) is " << fork.duration() << " seconds." << std::endl;
}
