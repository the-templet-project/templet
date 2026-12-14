#pragma once

/*--------------------------------------------------------------------------*/
/*  Copyright 2026 Sergei Vostokin                                          */
/*--------------------------------------------------------------------------*/

#include "glob.hpp"

#include <functional>
#include <istream>
#include <ostream>
#include <deque>

const double POLLING_INTERVAL = 0.25;//seconds

namespace templet {

    class map : public glob {
	public:
		map(wal&w): glob(w),_wal(w),_size(0),_master(false), 
			  _stage(INIT), _next(0), _inprocess(), _processed(0){}
		public:
		void init(unsigned size){
			_master=true;

			if(size==0){
				std::cerr << "nothing to map, size=0";
                exit(EXIT_FAILURE);
			}

			unsigned index, tag; std::string blob;
			if(_wal.read(0, tag, blob))return;
		
			std::ostringstream out; out << size;
			_wal.write(index,__set_size,out.str());

			if(index!=0) { 
				std::cerr << "failed to initialize: map size duplicated";
                exit(EXIT_FAILURE);
            }
		}
        inline void operator()(
			std::function<void(unsigned size)> init,
			std::function<void(unsigned iter)> map,
			std::function<void(unsigned iter, std::ostream&, bool mapped)> save
			= [](unsigned, std::ostream&, bool) {},
			std::function<void(unsigned iter, std::istream&, bool mapped)> load
			= [](unsigned, std::istream&, bool) {}
        ){ map::run(init,map,save,load); }
		void run(
			std::function<void(unsigned size)> init,
			std::function<void(unsigned iter)> map,
			std::function<void(unsigned iter, std::ostream&, bool mapped)> save
			= [](unsigned, std::ostream&, bool) {},
			std::function<void(unsigned iter, std::istream&, bool mapped)> load
			= [](unsigned, std::istream&, bool) {}
		){
			unsigned index, tag; std::string blob;

			while(_size==0){
				if(_wal.read(0, tag, blob)){
					if(tag!=__set_size){
						std::cerr << "bag WAL: cannot find map size";
                		exit(EXIT_FAILURE);
					}
					std::istringstream in(blob);
					in >> _size;
					
					if(_size==0){
						std::cerr << "bad WAL: wrong map size==0";
                		exit(EXIT_FAILURE);
					}
				}
				else
					templet::env::delay(POLLING_INTERVAL);
			}

			if(!_master) init(_size);

			_load = load;
			glob::init();

			if(_master){
				while(_stage==INIT){
					std::ostringstream out;
					save(_next,out,false);
					_write_unmapped(_next,out.str());
				}
				//_stage==MAP
				while(_stage!=READY){
					templet::env::delay(POLLING_INTERVAL);
					update();
				}
			}
			else{//worker
				while(_stage==INIT){
					templet::env::delay(POLLING_INTERVAL);
					update();
				}
				//_stage==MAP
				while(_stage!=READY){
					unsigned iter;
					if(_get_to_map(iter)){
						map(iter);
						
						std::ostringstream out;
						save(iter,out,true);
						_write_mapped(iter,out.str());
					}
				}
			}
			// _stage==READY
		}
	private:
		void _set_size(){
			update(
				__set_size,
				[](std::istream&, std::ostream&){}
			);
		}
		bool _get_to_map(unsigned& iter){
			bool result;
			update(
				__get_to_map,
				[this](std::istream&,std::ostream&out) {
					if(_stage==INIT){
						std::cerr << "_get_to_map error: _stage==INIT";
                		exit(EXIT_FAILURE);
					}
					if(_next==_size){
						if(_inprocess.empty()){out << 0 << ' ' << false; return;}
						
						unsigned iter=_inprocess.front();
						_inprocess.pop_front();
						_inprocess.push_back(iter);
						
						{ out << iter << ' ' << true;}
					}
					else{
						unsigned iter=_next++;
						_inprocess.push_back(iter);
						{ out << iter << ' ' << true;}
					} 
				},
				[&](std::istream&in){ 
					in >> iter >> result; 
				}	
			);
			return result;
		}
		void _write_unmapped(unsigned iter,const std::string& str){
			update(
				__write_unmapped,
				[&](std::ostream&out){
					out << iter << ' ' << str;
				},
				[this](std::istream&in, std::ostream&){
					if(_stage!=INIT){
						std::cerr << "_write_unmapped error: _stage!=INIT";
                		exit(EXIT_FAILURE);
					}
					unsigned iter;
					in >> iter; if(!_master)_load(iter,in,false);

					if(_next!=iter){
						std::cerr << "_write_unmapped error: _next!=iter";
                		exit(EXIT_FAILURE);
					}
					_next=iter+1;

					if(_next==_size){
						_next = 0;
						_stage = MAP;
					}
				}
			);
		}
		void _write_mapped(unsigned iter,const std::string& str){
			update(
				__write_mapped,
				[&](std::ostream&out){
					out << iter << ' ' << str;
				},
				[this](std::istream&in, std::ostream&){
					unsigned iter; in >> iter; 
					
					auto it = std::find(_inprocess.begin(),_inprocess.end(),iter);
					if(it!=_inprocess.end() && *it==iter){
						_inprocess.erase(it);
						if(_master)_load(iter,in,true);
						_processed++;
					}
					
					if(_processed==_size){
						if(!_inprocess.empty()){
							std::cerr << "_write_mapped error: _processed==_size, but !_inprocess.empty()";
							exit(EXIT_FAILURE);
						}
						_stage=READY;
					}
				}
			);
		}
	private:
		enum { __set_size=0, __write_unmapped=1, __get_to_map=2,  __write_mapped=3 };
		void on_init() override {
			_set_size();  
			unsigned it; _get_to_map(it);
			std::string str; _write_unmapped(0,str); _write_mapped(0,str);
		}
	private:
		std::function<void(unsigned iter, std::istream&, bool mapped)> _load;
	private:
		wal& _wal;
		unsigned _size;
		bool _master;
	private:
		enum {INIT,MAP,READY} _stage;
		unsigned _next;
		std::deque<unsigned> _inprocess;
		unsigned _processed;
	};
}
