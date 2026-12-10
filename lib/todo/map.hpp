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
		map(wal&w): glob(w), 
			_master(false), _size(0), _min_unprocessed_iter(0), _ready_to_map(false) { glob::init(); }
		map(const std::string& filename, bool lazy = true): glob(filename,lazy), 
			_master(false), _size(0), _min_unprocessed_iter(0), _ready_to_map(false) { glob::init(); }
		map(const char filename[], bool lazy = true): glob(filename,lazy),
			_master(false), _size(0), _min_unprocessed_iter(0), _ready_to_map(false) { glob::init(); }
	public:
		void init(unsigned size){
			_master=true; 
			if(_size==0) _set_size(size);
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

			if(_master && !_ready_to_map){
				while(!_ready_to_map){
					std::ostringstream out;
					save(_min_unprocessed_iter,out,false);
					_write_unmapped(_min_unprocessed_iter,out.str());
				}
			}	
			else{
				update();
				while(!_ready_to_map){ 
					templet::env::delay(POLLING_INTERVAL); 
					update();
				}
			}

			unsigned it;
			while(_get_to_map(it)){
				map(it);
				std::ostringstream out;
				save(it,out,true);
				_write_mapped(it,out.str());
			}
		}
	private:
		void _set_size(unsigned size){
			update(__set_size, [&](std::ostream&out) {
            	out << size;
			},
			[this](std::istream&in, std::ostream&) {
            	unsigned size; in >> _size;
            	_min_unprocessed_iter=0; _ready_to_map=false; _inprocess_iters.clear();
			});   
		}
		bool _get_to_map(unsigned& iter){
			// добавить update
			if(!_ready_to_map){
				std::cerr << "logical error: !_ready_to_map in _get_to_map()";
                exit(EXIT_FAILURE); 
			}

			if(_master){
				if(_min_unprocessed_iter==_size) return false;
				iter=_min_unprocessed_iter++;
				_inprocess_iters.push_back(iter);
				return true; 	
			}
			else{//worker
				if(_min_unprocessed_iter==_size){
					if(_inprocess_iters.empty()) return false;
					unsigned it=_inprocess_iters.front();
					_inprocess_iters.pop_front();
					_inprocess_iters.push_back(it);
					iter = it;
					return true;
				}
				else{
					iter=_min_unprocessed_iter++;
					_inprocess_iters.push_back(iter);
					return true;
				} 	
			}
		}
		void _write_unmapped(unsigned iter,const std::string& str){
			// добавить update
			std::istringstream in(str);
			_min_unprocessed_iter=iter+1;
			_load(iter,in,false);
			
			if(_min_unprocessed_iter==_size){
				_min_unprocessed_iter = 0;
				_ready_to_map = true;
			}
		}
		void _write_mapped(unsigned iter,const std::string& str){
			// добавить update
			std::istringstream in(str);
			_load(iter,in,true);
			auto it = std::find(_inprocess_iters.begin(),_inprocess_iters.end(),iter);
			if(*it==iter) _inprocess_iters.erase(it);
		}
	private:
		enum { __set_size, __get_to_map, __write_unmapped, __write_mapped };
		void on_init() override { 
			_set_size(0); 
			unsigned it; _get_to_map(it);
			std::string str; _write_unmapped(0,str); _write_mapped(0,str);
		}
	private:
		std::function<void(unsigned iter, std::istream&, bool mapped)> _load;
	private:
		bool _master;
		unsigned _size;
		bool _ready_to_map;
		unsigned _min_unprocessed_iter;
		std::deque<unsigned> _inprocess_iters;
	};
}
