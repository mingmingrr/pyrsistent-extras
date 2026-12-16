#pragma once

#include <sstream>
#include <variant>
#include <tuple>
#include <utility>
#include <optional>
#include <functional>
#include <regex>

#include <nanobind/nanobind.h>
#include <nanobind/operators.h>

#include "_utility.hpp"

namespace pyrsistent {
namespace nanobind {

namespace nb = ::nanobind;

template<typename Iterator>
struct object_iterator : public Iterator {
	using value_type = nb::object;
	using iterator_category = std::input_iterator_tag;
	template<typename... Args>
	object_iterator(Args&& ...args)
		: Iterator(std::forward<Args>(args)...) { }
	inline value_type operator *()
		{ return nb::borrow(Iterator::operator*()); }
	inline object_iterator operator ++()
		{ return object_iterator(Iterator::operator++()); }
};

template<typename Iterator>
struct repr_iterator : public Iterator {
	using value_type = std::string;
	template<typename... Args>
	repr_iterator(Args&& ...args)
		: Iterator(std::forward<Args>(args)...) { }
	inline value_type operator *() {
		std::ostringstream out;
		out << Iterator::operator*();
		return out.str();
	}
	inline repr_iterator operator ++()
		{ return repr_iterator(Iterator::operator++()); }
	inline repr_iterator operator ++(int x)
		{ return repr_iterator(Iterator::operator++(x)); }
};

template<typename Iterator>
struct pair_iterator : public Iterator {
	using value_type = std::pair<nb::object, nb::object>;
	using iterator_category = std::input_iterator_tag;
	template<typename... Args>
	pair_iterator(Args&& ...args)
		: Iterator(std::forward<Args>(args)...) { }
	inline value_type operator *() {
		auto tp = Iterator::operator*();
		return std::make_pair(nb::borrow(tp[0]), nb::borrow(tp[1]));
	}
	inline pair_iterator operator ++()
		{ return pair_iterator(Iterator::operator++()); }
};

struct object_view : public nb::object {
	using iterator = object_iterator<nb::iterator>;
	template<typename... Args>
	object_view(Args&& ...args)
		: nb::object(std::forward<Args>(args)...) { }
	inline iterator begin() const
		{ return iterator(nb::object::begin()); }
	inline iterator end() const
		{ return iterator(nb::object::end()); }
};

struct items_view : public nb::object {
	using iterator = pair_iterator<nb::iterator>;
	template<typename... Args>
	items_view(Args&& ...args)
		: nb::object(std::forward<Args>(args)...) { }
	iterator begin() const {
		nb::object items = this->attr("items")();
		if(nb::bool_(nb::getattr(*this, "_issorted", nb::bool_(false))))
			return iterator(items.begin());
		items = nb::list(items);
		items.attr("sort")();
		return iterator(items.begin());
	}
	inline iterator end() const
		{ return iterator(nb::object::end()); }
};

template<typename Cls, typename Evo>
std::tuple<nb::object, std::string, std::string> inherit_docstring(
	Cls src_obj, const char* src_attr,
	Evo dest_obj, const char* dest_attr,
	std::variant<std::nullopt_t, const char*,
		std::function<std::string(std::string)>> docstring,
	std::variant<std::nullopt_t, const char*,
		std::function<std::string(std::string)>> signature
) {
	nb::object func = src_obj.attr(src_attr);
	const char* src_cls = nb::str(src_obj.attr("__name__")).c_str();
	std::string src_meth = std::string(":meth:`") + src_cls + '.' + src_attr + '`';
	std::string doc = std::visit(overloaded {
		[&](std::nullopt_t) { return "See " + src_meth; },
		[&](const char* prefix) { return prefix + (' ' + src_meth); },
		[&](auto func) { return func(src_meth); },
	}, docstring);
	std::vector<std::string> sigs;
	if(std::holds_alternative<const char*>(signature)) {
		sigs.push_back(std::get<const char*>(signature));
	} else do {
		nb::object nbsigs = nb::getattr(func, "__nb_signature__", nb::none());
		if(!nb::isinstance<nb::tuple>(nbsigs)) break;
		for(auto nbsig : nbsigs) {
			if(!nb::isinstance<nb::tuple>(nbsig)) continue;
			if(nb::len(nbsig) < 1) continue;
			if(!nb::isinstance<nb::str>(nbsig[0])) continue;
			std::string sig = nb::cast<nb::str>(nbsig[0]).c_str();
			size_t paren = sig.find('(');
			if(paren != std::string::npos) sig.erase(0, paren);
			sigs.push_back(sig);
		}
	} while(false);
	if(sigs.empty()) {
		sigs.push_back(nb::str(nb::module_::import_
			("inspect").attr("signature")(func)).c_str());
	}
	const char* tname = nb::str(dest_obj.attr("__name__")).c_str();
	std::regex srcregex(std::string("\\b") + src_cls + "\\b");
	for(auto& sig : sigs) {
		sig = std::string("def ") + dest_attr + sig;
		sig = std::visit(overloaded {
			[&](std::nullopt_t) -> std::string { return sig; },
			[&](const char*) -> std::string { return sig; },
			[&](auto func) -> std::string { return func(sig); },
		}, signature);
		sig = std::regex_replace(sig, srcregex, tname);
	}
	std::ostringstream allsig;
	if(sigs.size() == 1) {
		allsig << sigs[0];
	} else if(sigs.size() > 1) {
		allsig << "@overload\n" << sigs[0];
		for(size_t i = 1; i < sigs.size(); ++i)
			allsig << ": ...\n@overload\n" << sigs[i];
	}
	return std::make_tuple(func, doc, allsig.str());
}

template<typename Value>
struct PyCompare: public Value {
	template<typename... Args>
	PyCompare(Args&& ...args) : Value(std::forward<Args>(args)...) { }
	inline constexpr bool operator ==(const Value& other) const { return this->equal(other); }
	inline constexpr bool operator !=(const Value& other) const { return this->not_equal(other); }
	friend std::ostream& operator <<(std::ostream& out, const PyCompare& value) {
		out << static_cast<Value>(value);
		return out;
	}
};

}
}

template<>
struct std::equal_to<nanobind::object> {
	bool operator ()(const nanobind::object& x, const nanobind::object& y) const {
		int rv = PyObject_RichCompareBool(x.ptr(), y.ptr(), Py_EQ);
		if(rv == -1) nanobind::raise_python_error();
		return rv;
	}
};

template<>
struct std::less<nanobind::object> {
	bool operator ()(const nanobind::object& x, const nanobind::object& y) const {
		int rv = PyObject_RichCompareBool(x.ptr(), y.ptr(), Py_LT);
		if(rv == -1) nanobind::raise_python_error();
		return rv;
	}
};

template<>
struct std::hash<nanobind::object> {
	size_t operator ()(const nanobind::object& obj) const {
		auto hash = PyObject_Hash(obj.ptr());
		if(hash == -1) nanobind::raise_python_error();
		return size_t(hash);
	}
};

template<typename Value>
struct std::hash<pyrsistent::nanobind::PyCompare<Value>> {
	size_t operator ()(const pyrsistent::nanobind::PyCompare<Value>& obj) const {
		return std::hash<Value>{}(obj);
	}
};

template<typename X, typename Y>
struct std::hash<std::pair<X, Y>> {
	size_t operator ()(const std::pair<X, Y>& obj) const {
		return pyrsistent::hash_combine(
			std::hash<std::decay_t<X>>{}(obj.first),
			std::hash<std::decay_t<X>>{}(obj.second));
	}
};

