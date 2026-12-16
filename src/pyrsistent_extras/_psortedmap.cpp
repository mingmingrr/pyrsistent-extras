#include <sstream>
#include <iostream>
#include <functional>
#include <optional>
#include <regex>

#include <nanobind/nanobind.h>
#include <nanobind/operators.h>
#include <nanobind/typing.h>
#include <nanobind/make_iterator.h>
#include <nanobind/stl/string.h>
#include <nanobind/stl/vector.h>
#include <nanobind/stl/optional.h>

namespace nb = nanobind;
using namespace nb::literals;

std::ostream& operator <<(std::ostream& out, const nb::handle& x)
	{ return out << nb::repr(x).c_str(); }

// std::ostream& operator <<(std::ostream& out, const nb::object& x)
	// { return out << nb::repr(x).c_str(); }

template<typename Key, typename Value>
std::ostream& operator <<(
	std::ostream& out,
	const std::pair<Key, Value>& x
) {
	return out << x.first << ": " << x.second;
}

#include "_utility.hpp"
#include "_nanobind.hpp"
#include "_mappingview.hpp"
#include "_psortedmap.hpp"

namespace pyr = pyrsistent;
namespace pyr_nb = pyrsistent::nanobind;

using SortedMap = pyr::SortedMap<
	pyr_nb::PyCompare<nb::object>, pyr_nb::PyCompare<nb::object>>;
using SortedMapNode = SortedMap::Node;

struct SortedMapEvolver { SortedMap sm; };

NB_MODULE(_psortedmap, mod) {
	mod.attr("K") = nb::type_var("K");
	mod.attr("V") = nb::type_var("V");
	mod.attr("T") = nb::type_var("T");

	auto cls = nb::class_<SortedMap>(mod, "PSortedMap", nb::is_generic(), R"(
		Persistent sorted map / dict

		Tries to follow the same naming conventions
		as the built in :class:`python:dict`
		and :class:`pyrsistent:pyrsistent.PMap` where feasible.

		Do not instantiate directly, instead use the factory
		functions :func:`sm` or :func:`psortedmap` to create an instance.

		The :class:`PSortedMap` implements the :class:`python:typing.Mapping`
		protocol and is :class:`python:collections.abc.Hashable`.
		Unlike :class:`pyrsistent:pyrsistent.PMap`,
		it does not support dot-notation for element access.

		Most operations are :math:`O(\log{n})` or :math:`O(n)`.

		The implementation uses a size balanced binary tree,
		based on Haskell's `Data.Map <https://hackage.haskell.org/package/
		containers-0.6.6/docs/Data-Map-Lazy.html>`_ from the package `containers
		<https://hackage.haskell.org/package/containers-0.6.6>`_,
		which is described in

			Stephen Adams,
			"Efficient sets: a balancing act",
			Journal of Functional Programming 3(4):553-562, October 1993,
			http://www.swiss.ai.mit.edu/~adams/BB/

		The following are examples of some common operations on persistent sorted maps:

		>>> sm1 = sm(a=1, b=3)
		>>> sm1
		psortedmap({'a': 1, 'b': 3})
		>>> sm2 = sm1.set('c', 3)
		>>> sm2
		psortedmap({'a': 1, 'b': 3, 'c': 3})
		>>> sm3 = sm2.remove('a')
		>>> sm3
		psortedmap({'b': 3, 'c': 3})
		>>> sm3['c']
		3
		>>> sm1 | sm3
		psortedmap({'a': 1, 'b': 3, 'c': 3})
	)", nb::sig("class PSortedMap(typing.Mapping[K, V], collections.abc.Hashable)"));
	cls.def(nb::init<>());

	cls.attr("_issorted") = true;

	cls.def("__getitem__", [](SortedMap sm, const nb::slice& slice) {
		if(!slice.attr("step").is_none())
			throw nb::value_error("slice step must be None");
		nb::object start = slice.attr("start"), stop = slice.attr("stop");
		if(!start.is_none()) sm = std::get<1>(sm.split(start));
		if(!stop.is_none()) sm = std::get<0>(sm.view(stop));
		return sm;
	}, R"(
	)", nb::sig("def __getitem__(self, key: slice) -> PSortedMap[K, V]"));

	cls.def("__getitem__", [](SortedMap sm, nb::object key) {
		auto value = sm.at(key);
		if(!value) throw nb::key_error(nb::str(key).c_str());
		return *value;
	}, R"(
	)", nb::sig("def __getitem__(self, key: K) -> V"));

	cls.def("get", [](SortedMap sm, nb::object key) {
		return sm.at(key).value_or(nb::none());
	}, "key"_a, nb::sig("def get(self, key: K) -> typing.Optional[V]"));

	cls.def("get", [](SortedMap sm, nb::object key, nb::object def) {
		return sm.at(key).value_or(def);
	}, nb::sig("def get(self, key: K, default: T) -> typing.Union[V, T]"), R"(
	)", "key"_a, "default"_a);

	cls.def("__contains__", [](SortedMap sm, nb::object key) {
		return bool(sm.at(key));
	}, R"(
	)", nb::sig("def __contains__(self, key: object) -> bool"));

	cls.def("set", [](SortedMap sm, nb::object key, nb::object value) {
		return sm.insert(key, value);
	}, R"(
	)", nb::sig("def set(self, key: K, value: V) -> PSortedMap[K, V]"));

	cls.def("remove", [](SortedMap sm, nb::object key) {
		auto [value, sm1] = sm.pop(key);
		if(!value) throw nb::key_error(nb::str(key).c_str());
		return sm1;
	}, R"(
	)", nb::sig("def remove(self, key: K) -> PSortedMap[K, V]"));

	cls.def("discard", [](SortedMap sm, nb::object key) {
		return sm.pop(key).second;
	}, R"(
	)", nb::sig("def discard(self, key: K) -> PSortedMap[K, V]"));

	cls.def_prop_ro("min", &SortedMap::front, R"(
	)", nb::sig("def min(self) -> typing.Tuple[K, V]"));

	cls.def_prop_ro("max", &SortedMap::back, R"(
	)", nb::sig("def max(self) -> typing.Tuple[K, V]"));

	cls.def("__len__", &SortedMap::size);

	cls.def("__bool__", &SortedMap::operator bool);

	cls.def("__repr__", [](const SortedMap& sm) {
		std::ostringstream out;
		using Iter = typename SortedMap::iterator;
		out << "psortedmap({" << pyr::SepByIterator{
			Iter(sm.begin()), Iter(sm.end()), ", "} << "})";
		return out.str();
	});

	cls.def("__str__", nb::repr,
		"Alias for :meth:`__repr__`");

	cls.def("__iter__", [](const nb::object& sm) {
		return nb::iter(sm.attr("keys")());
	}, R"(
		Create an iterator

		:math:`O(1)`

		Iterating the entire map is :math:`O(n)`.

		>>> i = iter(psortedmap({'a':1, 'b':2, 'c':3}))
		>>> next(i)
		'a'
		>>> next(i)
		'b'
		>>> next(i)
		'c'
		>>> next(i)
		Traceback (most recent call last):
		...
		StopIteration
	)", nb::sig("def __iter__(self) -> typing.Iterator[K]"));

	cls.def("__reversed__", [](const nb::object& sm) {
		return nb::iter(sm.attr("keys")().attr("__reversed__")());
	}, R"(
		Create an reverse iterator

		:math:`O(1)`

		Iterating the entire map is :math:`O(n)`.

		>>> i = reversed(psortedmap({'a':1, 'b':2, 'c':3}))
		>>> next(i)
		'c'
		>>> next(i)
		'b'
		>>> next(i)
		'a'
		>>> next(i)
		Traceback (most recent call last):
		...
		StopIteration
	)", nb::sig("def __reversed__(self) -> typing.Iterator[K]"));

	cls.def("__hash__", [](const SortedMap& sm) {
		return std::hash<SortedMap>{}(sm);
	}, R"(
		Calculate a hash

		:math:`O(n)`

		>>> hash(psortedmap({'a':1, 'b':2})) == hash(psortedmap({'a':1, 'b':2}))
		True
		>>> hash(psortedmap({'a':1, 'b':2})) == hash(psortedmap({'a':2, 'b':1}))
		False
	)", nb::sig("def __hash__(self) -> int"));

	cls.def("union", [mod](const SortedMap& self, nb::handle other) {
		if(other.is_none()) return self.unionwith(nb::cast<SortedMap>(mod.attr("psortedmap")(other)),
			[](const auto& key, const auto& left, const auto& right) { return right; });
	}, R"(
	)", nb::sig("def union(self, other: collections.abc.Mapping[K, V],"
		" func: typing.Optional[typing.Callable[[K, V, V], V]]) -> PSortedMap[K, V]"));

	cls.def("__eq__", &SortedMap::template operator == <pyr_nb::items_view>, R"(
		Return self == other

		:math:`O(n)`

		>>> psortedmap({'a':1,'b':2}) == psortedmap({'a':1,'b':2})
		True
		>>> psortedmap({'a':1,'b':2}) == psortedmap({'b':3,'c':4})
		False
		>>> psortedmap({'a':1,'b':2}) == {'a':1,'b':2}
		True
	)", nb::sig("def __eq__(self, other: object) -> bool"));
	cls.def("__ne__", &SortedMap::template operator != <pyr_nb::items_view>, R"(
		Return self != other

		:math:`O(n)`

		>>> psortedmap({'a':1,'b':2}) != psortedmap({'a':1,'b':2})
		False
		>>> psortedmap({'a':1,'b':2}) != psortedmap({'b':3,'c':4})
		True
		>>> psortedmap({'a':1,'b':2}) != {'a':1,'b':2}
		False
	)", nb::sig("def __ne__(self, other: object) -> bool"));

	cls.def("__lt__", &SortedMap::template operator < <pyr_nb::items_view>, R"(
		Return self < other

		:math:`O(n)`

		>>> psortedmap({'a':1,'b':2}) < psortedmap({'a':1,'b':2})
		False
		>>> psortedmap({'a':1,'b':2}) < psortedmap({'b':3,'c':4})
		True
		>>> psortedmap({'a':1,'b':2}) < psortedmap({'a':0,'b':1})
		False
		>>> psortedmap({'a':1,'b':2}) < {'a':1,'b':2}
		False
	)");
	cls.def("__gt__", &SortedMap::template operator > <pyr_nb::items_view>, R"(
		Return self > other

		:math:`O(n)`

		>>> psortedmap({'a':1,'b':2}) > psortedmap({'a':1,'b':2})
		False
		>>> psortedmap({'a':1,'b':2}) > psortedmap({'b':3,'c':4})
		False
		>>> psortedmap({'a':1,'b':2}) > psortedmap({'a':0,'b':1})
		True
		>>> psortedmap({'a':1,'b':2}) > {'a':1,'b':2}
		False
	)");
	cls.def("__le__", &SortedMap::template operator <= <pyr_nb::items_view>, R"(
		Return self <= other

		:math:`O(n)`

		>>> psortedmap({'a':1,'b':2}) <= psortedmap({'a':1,'b':2})
		True
		>>> psortedmap({'a':1,'b':2}) <= psortedmap({'b':3,'c':4})
		True
		>>> psortedmap({'a':1,'b':2}) <= psortedmap({'a':0,'b':1})
		False
		>>> psortedmap({'a':1,'b':2}) <= {'a':1,'b':2}
		True
	)");
	cls.def("__ge__", &SortedMap::template operator >= <pyr_nb::items_view>, R"(
		Return self >= other

		:math:`O(n)`

		>>> psortedmap({'a':1,'b':2}) >= psortedmap({'a':1,'b':2})
		True
		>>> psortedmap({'a':1,'b':2}) >= psortedmap({'b':3,'c':4})
		False
		>>> psortedmap({'a':1,'b':2}) >= psortedmap({'a':0,'b':1})
		True
		>>> psortedmap({'a':1,'b':2}) >= {'a':1,'b':2}
		True
	)");

	cls.def("__setstate__", [mod](SortedMap& sm, nb::object xs) {
		new (&sm) SortedMap(nb::cast<SortedMap>(mod.attr("psortedmap")(xs)));
	}, R"(
		Support method for :mod:`python:pickle`

		:math:`O(n)`

		>>> import pickle
		>>> pickle.loads(pickle.dumps(psortedmap({'a':1,'b':2})))
		psortedmap({'a': 1, 'b': 2})
	)");
	cls.def("__getstate__", [](nb::object sm) {
		return nb::tuple(sm.attr("items")());
	}, R"(
		Support method for :mod:`python:pickle`

		:math:`O(n)`

		>>> import pickle
		>>> pickle.loads(pickle.dumps(psortedmap({'a':1,'b':2})))
		psortedmap({'a': 1, 'b': 2})
	)");

	auto abc = nb::module_::import_("collections.abc");
	// abc.attr("Mapping").attr("register")(cls);
	abc.attr("Hashable").attr("register")(cls);

	pyr::mappingview::ItemsView<SortedMap>::attach(mod, cls, "K, V");
	pyr::mappingview::KeysView<SortedMap>::attach(mod, cls, "K");
	pyr::mappingview::ValuesView<SortedMap>::attach(mod, cls, "V");

	auto evo = nb::class_<SortedMapEvolver>(mod, "PSortedMapEvolver", nb::is_generic(), R"(
		Evolver for :class:`PSortedMap`

		The evolver acts as a mutable view of the map with "transaction
		like" semantics. No part of the underlying map is updated, it is
		still fully immutable. Furthermore multiple evolvers created from the
		same psortedmap do not interfere with each other.

		You may want to use an evolver instead of working directly with
		:class:`PSortedMap` in the following cases:

		- Multiple updates are done to the same map and the
			intermediate results are of no interest. In this case using an
			evolver may be easier to work with.
		- You need to pass a dict into a legacy function or a function
			that you have no control over which performs in place mutations
			of dicts. In this case pass an evolver instance instead and then
			create a new psortedmap from the evolver once the function returns.

		The following example illustrates a typical workflow when working with
		evolvers:

		Create the evolver and perform various mutating updates to it:

		>>> sm1 = sm(a=1, b=3)
		>>> evo1 = sm1.evolver()
		>>> evo1['c'] = 3
		>>> evo1.discard('a')
		>>> evo1
		psortedmap({'b': 3, 'c': 3}).evolver()

		The underlying psortedmap remains the same:

		>>> sm1
		psortedmap({'a': 1, 'b': 3})

		The changes are kept in the evolver. An updated psortedmap can be
		created using the persistent() function on the evolver.

		>>> sm2 = evo1.persistent()
		>>> sm2
		psortedmap({'b': 3, 'c': 3})
	)", nb::sig("class PSortedMapEvolver(collections.abc.MutableMapping[K, V])"));

	evo.attr("_issorted") = true;

	evo.def("persistent", [](const SortedMapEvolver& evo) { return evo.sm; }, R"(
		Extract the sorted map from the evolver

		:math:`O(1)`

		>>> sm = psortedmap({'a':1, 'b':2, 'c':3})
		>>> sm.evolver().persistent()
		psortedmap({'a': 1, 'b': 2, 'c': 3})
	)", nb::sig("def persistent(self) -> PSortedMap[K, V]"));

	cls.def("evolver", [](const SortedMap& sm) { return SortedMapEvolver{sm}; }, R"(
		Create a :class:`PSortedMapEvolver`

		:math:`O(1)`
	)", nb::sig("def evolver(self) -> PSortedMapEvolver[K, V]"));

	for(auto name: {
		"__len__", "__bool__", "__contains__", "__getitem__", "get",
		"__eq__", "__ne__", "__lt__", "__le__", "__gt__", "__ge__",
		"items", "keys", "values", "__iter__", "__reversed__", "__getstate__",
	}) {
		auto [ func, doc, sig ] = pyr_nb::inherit_docstring(
			cls, name, evo, name, "Alias of", std::nullopt);
		evo.def(name, [func=func](const SortedMapEvolver& evo, nb::args args, nb::kwargs kwargs) {
			return func(nb::cast(evo.sm), *args, **kwargs);
		}, doc.c_str(), nb::sig(sig.c_str()));
	}

	for(auto name: {"__repr__", "__str__"}) {
		auto [ func, doc, sig ] = pyr_nb::inherit_docstring(
			cls, name, evo, name, "Alias of", std::nullopt);
		evo.def(name, [func=func](SortedMapEvolver& evo) {
			return func(nb::cast(evo.sm)) + nb::str(".evolver()");
		}, doc.c_str(), nb::sig(sig.c_str()));
	}

	for(auto name: {"__setstate__"}) {
		auto [ func, doc, sig ] = pyr_nb::inherit_docstring(
			cls, name, evo, name, "Evolver version of", std::nullopt);
		evo.def(name, [mod](SortedMapEvolver& evo, nb::object xs) {
			new (&evo) SortedMapEvolver{SortedMap(
				nb::cast<SortedMap>(mod.attr("psortedmap")(xs)))};
			}, doc.c_str(), nb::sig(sig.c_str()));
	}

	for(auto name: {
		"set", // "mset", "extend", "delete", "transform",
	}) {
		auto [ func, doc, sig ] = pyr_nb::inherit_docstring(
			cls, name, evo, name, "Mutable version of", std::nullopt);
		evo.def(name, [func=func](SortedMapEvolver& evo, nb::args args, nb::kwargs kwargs) {
			evo.sm = nb::cast<SortedMap>(func(nb::cast(evo.sm), *args, **kwargs));
			return evo;
		}, doc.c_str(), nb::sig(sig.c_str()));
	}

	for(auto name: {
		"remove", "discard", // "extend", "append", "insert", "reverse",
	}) {
		auto [ func, doc, sig ] = pyr_nb::inherit_docstring(
			cls, name, evo, name, "Mutable version of", [](std::string str)
			{ return std::regex_replace(str, std::regex("\\s*->\\s*.*"), " -> None"); });
		evo.def(name, [func=func](SortedMapEvolver& evo, nb::args args, nb::kwargs kwargs) {
			evo.sm = nb::cast<SortedMap>(func(nb::cast(evo.sm), *args, **kwargs));
		}, doc.c_str(), nb::sig(sig.c_str()));
	}

	// for(auto [source, target] : {
		// std::make_pair("extend", "__iadd__"),
	// }) {
		// auto [ func, doc, sig ] = pyr_nb::inherit_docstring(
			// cls, source, evo, target, "Mutable version of", std::nullopt);
		// evo.def(target, [func=func](Evolver& evo, nb::args args, nb::kwargs kwargs) {
			// evo.sm = nb::cast<SortedMap>(func(nb::cast(evo.sm), *args, **kwargs));
			// return evo;
		// }, doc.c_str(), nb::sig(sig.c_str()));
	// }

	for(auto [source, target] : {
		std::make_pair("set", "__setitem__"),
		std::make_pair("remove", "__delitem__"),
	}) {
		auto [ func, doc, sig ] = pyr_nb::inherit_docstring(
		cls, source, evo, target, "Mutable version of", [](std::string str)
			{ return std::regex_replace(str, std::regex("\\s*->\\s*.*"), " -> None"); });
		evo.def(target, [func=func](SortedMapEvolver& evo, nb::args args, nb::kwargs kwargs) {
			evo.sm = nb::cast<SortedMap>(func(nb::cast(evo.sm), *args, **kwargs));
		}, doc.c_str(), nb::sig(sig.c_str()));
	}

	for(auto name: {"min", "max"}) {
		auto [ func, doc, sig ] = pyr_nb::inherit_docstring(
			cls, name, evo, name, "Alias", "(self) -> typing.Tuple[K, V]");
		evo.def_prop_ro(name, [name](SortedMapEvolver& evo) {
			return (nb::object)nb::cast(evo.sm).attr(name);
		}, doc.c_str(), nb::sig(sig.c_str()));
	}

	mod.def("psortedmap", []() { return SortedMap(); },
		nb::sig("def psortedmap() -> PSortedMap[typing.Any, typing.Any]"));
	mod.def("psortedmap", [](const SortedMap& sm) { return sm; },
		nb::sig("def psortedmap(items: PSortedMap[K, V]) -> PSortedMap[K, V]"));
	mod.def("psortedmap", [](const SortedMapEvolver& evo) { return evo.sm; },
		nb::sig("def psortedmap(items: PSortedMapEvolver[K, V]) -> PSortedMap[K, V]"));
	mod.def("psortedmap", [](const nb::object& xs, const std::optional<nb::object>& func) {
		using Iter = pyr_nb::pair_iterator<nb::iterator>;
		nb::object iter = xs;
		if(nb::hasattr(xs, "items")) {
			try { iter = xs.attr("items")(); }
			catch(const nb::python_error&) { }
		}
		if(!func) return SortedMap(Iter(iter.begin()), Iter(iter.end()),
			[](const nb::object& k, const nb::object& x, const nb::object& y)
			{ return y; });
		return SortedMap(Iter(iter.begin()), Iter(iter.end()),
			[func](const nb::object& k, const nb::object& x, const nb::object& y)
			{ return (*func)(k, x, y); });
	}, "items"_a, "func"_a = std::nullopt, R"(
		Create a :class:`PSortedMap` from the given items

		An optional `func` parameter specifies how values are merged
		in the case of duplicate keys. By default it keeps the last value.

		:math:`O(n)` if sorted
		:math:`O(n\log{n})` otherwise

		>>> psortedmap()
		psortedmap({})
		>>> psortedmap({'a': 1, 'b': 2})
		psortedmap({'a': 1, 'b': 2})
		>>> psortedmap([('a', 1), ('b', 2)])
		psortedmap({'a': 1, 'b': 2})
		>>> psortedmap((('a', n) for n in range(5)), func=lambda k, x, y: x + y)
		psortedmap({'a': 10})
	)", nb::sig("def psortedmap("
		"items: typing.Union[typing.Mapping[K, V], typing.Iterable[typing.Tuple[K, V]]], "
		"func: typing.Optional[typing.Callable[[K, V, V], V]] = None) -> PSortedMap[K, V]"));

	mod.def("sm", [](const nb::kwargs& xs) {
		auto iter = xs.attr("items")();
		using Iter = pyr_nb::pair_iterator<nb::iterator>;
		return SortedMap(Iter(iter.begin()), Iter(iter.end()),
			[](const nb::object& k, const nb::object& x, const nb::object& y)
			{ return y; });
	}, R"(
		Shorthand for :func:`psortedmap`

		>>> sq(a=1, b=2)
		psortedmap({'a': 1, 'b': 2})
	)", nb::sig("def sm(**items: T) -> PSortedMap[str, T]"));
}

