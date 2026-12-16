from __future__ import annotations
from typing import List, Dict, Tuple, no_type_check, Any, TypeVar, Callable

from pyrsistent_extras import _psortedmap as module
from pyrsistent_extras._psortedmap import psortedmap, PSortedMap, sm, PSortedMapEvolver
import pyrsistent_extras.lenses

from hypothesis import given, strategies as st
import functools
import itertools
import hypothesis
import pytest
import doctest
import operator
import pickle
from lenses import lens # type: ignore
from pytest_check import check, raises

# @pytest.mark.skip
def test_doctest():
	flags = doctest.ELLIPSIS | doctest.IGNORE_EXCEPTION_DETAIL
	fails, _ = doctest.testmod(module, optionflags=flags)
	assert fails == 0

K = TypeVar('K')
V = TypeVar('V')
A = TypeVar('A')
B = TypeVar('B')

small_ints = st.integers(min_value=0, max_value=100)

def item_tuples(
	keys: st.SearchStrategy[K] = small_ints,
	values: st.SearchStrategy[V] = small_ints,
	sort: bool = True,
) -> st.SearchStrategy[List[Tuple[K, V]]]:
	return st.dictionaries(keys, values).map(
		lambda xs: (sorted if sort else list)(xs.items()))

@hypothesis.settings(max_examples=10)
@given(item_tuples())
def test_properties(items: List[Tuple[int, int]]):
	smap = psortedmap(items)
	evo = smap.evolver()
	keys, values = [k for k, _ in items], [v for _, v in items]
	with check: assert isinstance(smap, PSortedMap)
	with check: assert isinstance(evo, PSortedMapEvolver)
	with check: assert bool(smap) == bool(items)
	with check: assert bool(evo) == bool(items)
	with check: assert len(smap) == len(items)
	with check: assert len(evo) == len(items)
	with check: assert eval(repr(smap)) == smap
	with check: assert eval(repr(evo)) == evo
	with check: assert pickle.loads(pickle.dumps(smap)) == smap
	with check: assert pickle.loads(pickle.dumps(evo)) == evo
	with check: assert list(smap) == keys
	with check: assert list(evo) == keys
	with check: assert list(reversed(smap)) == keys[::-1]
	with check: assert list(reversed(evo)) == keys[::-1]
	with check: assert list(smap.items()) == items
	with check: assert list(evo.items()) == items
	with check: assert list(reversed(smap.items())) == items[::-1]
	with check: assert list(reversed(evo.items())) == items[::-1]
	with check: assert list(smap.keys()) == keys
	with check: assert list(evo.keys()) == keys
	with check: assert list(reversed(smap.keys())) == keys[::-1]
	with check: assert list(reversed(evo.keys())) == keys[::-1]
	with check: assert list(smap.values()) == values
	with check: assert list(evo.values()) == values
	with check: assert list(reversed(smap.values())) == values[::-1]
	with check: assert list(reversed(evo.values())) == values[::-1]

@given(item_tuples(keys=st.text(st.characters(categories=['Ll']))))
def test_keywords(items: List[Tuple[str, int]]):
	smap = psortedmap(items)
	evo = smap.evolver()
	with check: assert smap == sm(**dict(items))
	with check: assert evo == sm(**dict(items))

@given(item_tuples(), item_tuples())
def test_binops(items1: List[Tuple[int, int]], items2: List[Tuple[int, int]]):
	smap1, smap2 = psortedmap(items1), psortedmap(items2)
	evo1, evo2 = smap1.evolver(), smap2.evolver()
	dict1, dict2 = dict(items1), dict(items2)
	for op in [operator.eq, operator.ne, operator.gt, operator.ge, operator.lt, operator.le]:
		with check: assert {op(items1, items2)} == set(itertools.islice(itertools.starmap(op,
			itertools.product([smap1, evo1, dict1], [smap2, evo2, dict2])), 8))

@given(item_tuples(), small_ints, small_ints)
def test_view(items: List[Tuple[int, int]], n1: int, n2: int):
	n1, n2 = sorted([n1, n2])
	smap = psortedmap(items)
	evo = smap.evolver()
	if items:
		with check: assert smap.min == items[0]
		with check: assert evo.min == items[0]
		with check: assert smap.max == items[-1]
		with check: assert evo.max == items[-1]
	else:
		with raises(IndexError): smap.min
		with raises(IndexError): evo.min
		with raises(IndexError): smap.max
		with raises(IndexError): evo.max
	with check: assert all(x < n1 for x in smap[:n1].keys())
	with check: assert all(x < n1 for x in evo[:n1].keys())
	with check: assert all(n1 <= x < n2 for x in smap[n1:n2].keys())
	with check: assert all(n1 <= x < n2 for x in evo[n1:n2].keys())
	with check: assert all(n2 <= x for x in smap[n2:].keys())
	with check: assert all(n2 <= x for x in evo[n2:].keys())
	with check: assert len(smap[:n1]) + len(smap[n1:n2]) + len(smap[n2:]) == len(smap)
	with check: assert len(evo[:n1]) + len(evo[n1:n2]) + len(evo[n2:]) == len(evo)
