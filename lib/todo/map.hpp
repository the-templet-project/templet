#pragma once

/*--------------------------------------------------------------------------*/
/*  Copyright 2026 Sergei Vostokin                                          */
/*--------------------------------------------------------------------------*/

#include "glob.hpp"

#include <functional>
#include <istream>
#include <ostream>
#include <deque>

const double POLLING_INTERVAL = 0.5;//seconds

namespace templet {

    class map : public glob {
	public:
		map(wal&w): glob(w),_wal(w), 
			_master(false), _size(0), _min_unprocessed_iter(0),
			_ready_to_map(false), _finished(false) {}
		public:
		void init(unsigned size){
			_master=true;

			if(size==0){
				std::cerr << "nothing to map, size=0";
                exit(EXIT_FAILURE);
			}

			unsigned index, tag; std::string blob;
			if(_wal.read(0, tag, blob)){
				if(tag!=__set_size){
					std::cerr << "cannot find map size";
                	exit(EXIT_FAILURE);
				}
				return;
			}
		
			std::ostringstream out; out << size;
			_wal.write(index,__set_size, out.str());

			if(index!=0) { std::cerr << "cannot initialize map size";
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
			_load = load;
			glob::init();

			while(_size==0){update();templet::env::delay(POLLING_INTERVAL);}
			init(_size);

			if(_master && !_ready_to_map){
				while(!_ready_to_map){
					std::ostringstream out;
					save(_min_unprocessed_iter,out,false);
					_write_unmapped(_min_unprocessed_iter,out.str());
				}
			}	
			else{
				while(!_ready_to_map){ 
					templet::env::delay(POLLING_INTERVAL); 
					update();
				}
			}

			if(_master){
				while(!_finished){
					templet::env::delay(POLLING_INTERVAL); 
					update();
				}
			}
			else{
				unsigned it;
				while(_get_to_map(it)){
					map(it);
					std::ostringstream out;
					save(it,out,true);
					_write_mapped(it,out.str());
				}
			}
		}
	private:
		void _set_size(){
			update(
				__set_size,
				[this](std::istream&in, std::ostream&) {
            		in >> _size;
				}
			);   
		}
		bool _get_to_map(unsigned& iter){
			bool ret;
			update(
				__get_to_map,
				[this](std::istream&,std::ostream&out) {
					unsigned iter;
					if(_min_unprocessed_iter==_size){
						if(_inprocess_iters.empty()){out << iter << ' ' << false; return;}
						unsigned it=_inprocess_iters.front();
						_inprocess_iters.pop_front();
						_inprocess_iters.push_back(it);
						iter = it;
						{ out << iter << ' ' << true;}
					}
					else{
						iter=_min_unprocessed_iter++;
						_inprocess_iters.push_back(iter);
						{ out << iter << ' ' << true;}
					} 
				},
				[&](std::istream&in){ 
					in >> iter >> ret; 
				}	
			);
			return ret;
		}
		void _write_unmapped(unsigned iter,const std::string& str){
			update(
				__write_unmapped,
				[&](std::ostream&out){
					out << iter << ' ' << str;
				},
				[this](std::istream&in, std::ostream&){
					unsigned iter;
					in >> iter; _load(iter,in,false);
					
					_min_unprocessed_iter=iter+1;

					if(_min_unprocessed_iter==_size){
						_min_unprocessed_iter = 0;
						_ready_to_map = true;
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
					unsigned iter;
					in >> iter; _load(iter,in,true);
					
					auto it = std::find(_inprocess_iters.begin(),_inprocess_iters.end(),iter);
					if(*it==iter) _inprocess_iters.erase(it);
					if(_min_unprocessed_iter==_size && _inprocess_iters.empty()) _finished = true;
				}
			);
		}
	private:
		enum { __set_size, __get_to_map, __write_unmapped, __write_mapped };
		void on_init() override { 
			_set_size(); 
			unsigned it; _get_to_map(it);
			std::string str; _write_unmapped(0,str); _write_mapped(0,str);
		}
	private:
		std::function<void(unsigned iter, std::istream&, bool mapped)> _load;
	private:
		wal& _wal;
	private:
		bool _master;
		unsigned _size;
		bool _ready_to_map;
		bool _finished;
		unsigned _min_unprocessed_iter;
		std::deque<unsigned> _inprocess_iters;
	};
}
