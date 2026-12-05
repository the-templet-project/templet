#pragma once

/*--------------------------------------------------------------------------*/
/*  Copyright 2026 Sergei Vostokin                                          */
/*--------------------------------------------------------------------------*/

#include "glob.hpp"

#include <functional>
#include <istream>
#include <ostream>
#include <deque>

const double SCAN_INTERVAL = 0.5;//seconds

namespace templet {

    class map : public glob {
	public:
		map(wal&w): glob(w), 
			_master(false), _size(0), _unprocessed_counter(0), _ready_to_map(false) { glob::init(); }
		map(const std::string& filename, bool lazy = true): glob(filename,lazy), 
			_master(false), _size(0), _unprocessed_counter(0), _ready_to_map(false) { glob::init(); }
		map(const char filename[], bool lazy = true): glob(filename,lazy),
			_master(false), _size(0), _unprocessed_counter(0), _ready_to_map(false) { glob::init(); }
	public:
		void init(unsigned size){
			_master=true; _init(size);
			///////////////////////////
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
			update();
			while(!_ready_to_map){ 
				templet::env::delay(SCAN_INTERVAL); 
				update();
			}
			init(_size);

			////////////////
			unsigned it;
			while(_next_iter(it)){
				map(it);
			}
			////////////////
		}
	private:
		void _init(unsigned size){
			update(_init_, [&](std::ostream&out) {
            	out << size;
				},
		[this](std::istream&in, std::ostream&) {
            	unsigned size; in >> _size;
            	_unprocessed_counter=0; _inprocess.clear();
				_ready_to_map=true;
			});   
		}
		bool _next_iter(unsigned& iter){
			///////////////////
			iter = 0;
			return false;
		}
	private:
		enum { _init_, _next_iter_ };
		void on_init() override { 
			_init(0); 
			unsigned iter; _next_iter(iter); 
		}
	private:
		bool _master;
		unsigned _size;
		bool _ready_to_map;
		unsigned _unprocessed_counter;
		std::deque<unsigned> _inprocess;
	};
}
