#pragma once

#include <string>
#include <utility>

#include <nanobind/nanobind.h>
#include <nanobind/make_iterator.h>

#include "_nanobind.hpp"

namespace pyrsistent {
namespace mappingview {

using namespace std::string_literals;

namespace nb = ::nanobind;

// template<typename Iterator>
// struct KeysIterator : public Iterator {
	// using value_type = nb::object;
	// using iterator_category = std::input_iterator_tag;
	// template<typename... Args>
	// KeysIterator(Args&& ...args)
		// : Iterator(std::forward<Args>(args)...) { }
	// inline value_type operator *()
		// { return Iterator::operator*().first; }
	// inline KeysIterator operator ++()
		// { return KeysIterator(Iterator::operator++()); }
// };

// template<typename Iterator>
// struct ValuesIterator : public Iterator {
	// using value_type = nb::object;
	// using iterator_category = std::input_iterator_tag;
	// template<typename... Args>
	// ValuesIterator(Args&& ...args)
		// : Iterator(std::forward<Args>(args)...) { }
	// inline value_type operator *()
		// { return Iterator::operator*().second; }
	// inline ValuesIterator operator ++()
		// { return ValuesIterator(Iterator::operator++()); }
// };

template<typename Cls>
struct ItemsView {
	Cls value;
	static nb::class_<ItemsView> attach(nb::module_ mod, nb::class_<Cls> cls, const std::string& type) {
		using namespace nb::literals;
		std::string name = nb::cast<std::string>(cls.attr("__name__")) + "ItemsView";
		auto view = nb::class_<ItemsView>(mod, name.c_str(), nb::is_generic(),
			nb::sig(("class "s + name + "(collections.abc.ItemsView[" + type + "])").c_str()));
		view.def("__iter__", [name=name + "Iterator"](const ItemsView& obj) {
			return nb::make_iterator(nb::type<Cls>(), name.c_str(), obj.value.begin(), obj.value.end());
		}, nb::sig(("def __iter__(self) -> typing.Iterator[typing.Tuple["s + type + "]]").c_str()));
		view.def("__reversed__", [name=name + "ReverseIterator"](const ItemsView& obj) {
			return nb::make_iterator(nb::type<Cls>(), name.c_str(), obj.value.rbegin(), obj.value.rend());
		}, nb::sig(("def __reversed__(self) -> typing.Iterator[typing.Tuple["s + type + "]]").c_str()));
		view.def("__repr__", [](const ItemsView& obj) {
			return nb::repr(nb::cast(obj.value)) + nb::str(".items()");
		}, nb::sig("def __repr__(self) -> str"));
		view.def("__len__", [](const ItemsView& obj) {
			return nb::len(nb::cast(obj.value));
		});
		view.def("__contains__", [](const ItemsView& obj, nb::object value) {
			nb::tuple tup;
			if(!nb::try_cast(value, tup)) return false;
			return tup.size() == 2
				&& nb::bool_(nb::cast(obj.value).attr("__contains__")(tup[0]))
				&& std::equal_to<nb::object>{}(nb::cast(obj.value)[tup[0]], tup[1]);
		}, "item"_a);
		auto abc = nb::module_::import_("collections.abc");
		abc.attr("ItemsView").attr("register")(view);
		for(auto name: {
			"__le__", "__lt__", "__eq__", "__ne__", "__gt__", "__ge__", "__and__",
			"__or__", "__sub__", "__rsub__", "__xor__", "__rxor__", "isdisjoint"
		}) {
			view.attr(name) = abc.attr("Set").attr(name);
		}
		cls.def("items", [](const Cls& obj) { return ItemsView<Cls>{obj}; },
			nb::sig(("def items(self) -> "s + name + "[" + type + "]").c_str()));
		return view;
	}
};

template<typename Cls>
struct KeysView {
	Cls value;
	static nb::class_<KeysView> attach(nb::module_ mod, nb::class_<Cls> cls, const std::string& type) {
		using namespace nb::literals;
		std::string name = nb::cast<std::string>(cls.attr("__name__")) + "KeysView";
		auto view = nb::class_<KeysView>(mod, name.c_str(), nb::is_generic(),
			nb::sig(("class "s + name + "(collections.abc.KeysView[" + type + "])").c_str()));
		view.def("__iter__", [name=name + "Iterator"](const KeysView& obj) {
			return nb::make_key_iterator(nb::type<Cls>(), name.c_str(), obj.value.begin(), obj.value.end());
		}, nb::sig(("def __iter__(self) -> typing.Iterator["s + type + "]").c_str()));
		view.def("__reversed__", [name=name + "ReverseIterator"](const KeysView& obj) {
			return nb::make_key_iterator(nb::type<Cls>(), name.c_str(), obj.value.rbegin(), obj.value.rend());
		}, nb::sig(("def __reversed__(self) -> typing.Iterator["s + type + "]").c_str()));
		view.def("__repr__", [](const KeysView& obj) {
			return nb::repr(nb::cast(obj.value)) + nb::str(".keys()");
		}, nb::sig("def __repr__(self) -> str"));
		view.def("__len__", [](const KeysView& obj) {
			return nb::len(nb::cast(obj.value));
		});
		view.def("__contains__", [](const KeysView& obj, nb::object value) {
			return nb::cast(obj.value).attr("__contains__")(value);
		}, "item"_a);
		auto abc = nb::module_::import_("collections.abc");
		abc.attr("KeysView").attr("register")(view);
		for(auto name: {
			"__le__", "__lt__", "__eq__", "__ne__", "__gt__", "__ge__", "__and__",
			"__or__", "__sub__", "__rsub__", "__xor__", "__rxor__", "isdisjoint"
		}) {
			view.attr(name) = abc.attr("Set").attr(name);
		}
		cls.def("keys", [](const Cls& obj) { return KeysView<Cls>{obj}; },
			nb::sig(("def keys(self) -> "s + name + "[" + type + "]").c_str()));
		return view;
	}
};

template<typename Cls>
struct ValuesView {
	Cls value;
	static nb::class_<ValuesView> attach(nb::module_ mod, nb::class_<Cls> cls, const std::string& type) {
		using namespace nb::literals;
		std::string name = nb::cast<std::string>(cls.attr("__name__")) + "ValuesView";
		auto view = nb::class_<ValuesView>(mod, name.c_str(), nb::is_generic(),
			nb::sig(("class "s + name + "(collections.abc.ValuesView[" + type + "])").c_str()));
		view.def("__iter__", [name=name + "Iterator"](const ValuesView& obj) {
			return nb::make_value_iterator(nb::type<Cls>(), name.c_str(), obj.value.begin(), obj.value.end());
		}, nb::sig(("def __iter__(self) -> typing.Iterator["s + type + "]").c_str()));
		view.def("__reversed__", [name=name + "ReverseIterator"](const ValuesView& obj) {
			return nb::make_value_iterator(nb::type<Cls>(), name.c_str(), obj.value.rbegin(), obj.value.rend());
		}, nb::sig(("def __reversed__(self) -> typing.Iterator["s + type + "]").c_str()));
		view.def("__repr__", [](const ValuesView& obj) {
			return nb::repr(nb::cast(obj.value)) + nb::str(".values()");
		}, nb::sig("def __repr__(self) -> str"));
		view.def("__len__", [](const ValuesView& obj) {
			return nb::len(nb::cast(obj.value));
		});
		view.def("__contains__", [](const ValuesView& obj, const nb::object& value) {
			return obj.value.end() != std::find_if(obj.value.begin(), obj.value.end(),
				[&value](const auto& x) { return std::equal_to<nb::object>{}(x.second, value); });
		}, "item"_a);
		auto abc = nb::module_::import_("collections.abc");
		abc.attr("ValuesView").attr("register")(view);
		cls.def("values", [](const Cls& obj) { return ValuesView<Cls>{obj}; },
			nb::sig(("def values(self) -> "s + name + "[" + type + "]").c_str()));
		return view;
	}
};

}
}
