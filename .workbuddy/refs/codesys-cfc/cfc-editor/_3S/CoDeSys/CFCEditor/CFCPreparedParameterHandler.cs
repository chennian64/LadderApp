using System;
using System.Collections.Generic;
using System.Linq;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal class CFCPreparedParameterHandler
{
	private static CFCPreparedParameterHandler s_Instance;

	private LDictionary<long, object> _idToValue = new LDictionary<long, object>();

	private LDictionary<long, long> _idToBoxId = new LDictionary<long, long>();

	private Lazy<HashSet<long>> _clearedElements = new Lazy<HashSet<long>>();

	internal static CFCPreparedParameterHandler Instance
	{
		get
		{
			if (s_Instance == null)
			{
				s_Instance = new CFCPreparedParameterHandler();
			}
			return s_Instance;
		}
	}

	internal IEnumerable<long> ClearedParameterElementIds => _clearedElements.Value;

	internal int ParameterValueCount => _idToValue.Count;

	internal IEnumerable<KeyValuePair<long, object>> ParameterValues => _idToValue;

	internal bool PreparedValuesPending { get; set; }

	private CFCPreparedParameterHandler()
	{
	}

	internal void AddParameterValue(long nParameterId, object value, long nBoxId)
	{
		PreparedValuesPending = true;
		_idToValue[nParameterId] = value;
		_idToBoxId[nParameterId] = nBoxId;
	}

	internal void RemoveParameterValue(long nParameterId)
	{
		_idToValue.Remove(nParameterId);
		_idToBoxId.Remove(nParameterId);
	}

	internal void ClearParameter(long nParameterId)
	{
		if (_idToBoxId.TryGetValue(nParameterId, out var value))
		{
			_clearedElements.Value.Add(value);
			RemoveParameterValue(nParameterId);
			if (_idToValue.Count == 0)
			{
				PreparedValuesPending = false;
			}
		}
	}

	internal int GetParameterCount(IEnumerable<long> ids)
	{
		return _idToValue.Where((KeyValuePair<long, object> p) => ids.Any((long q) => q == p.Key)).Count();
	}

	internal IEnumerable<long> GetParameters(long nBoxId)
	{
		return from p in _idToBoxId
			where p.Value.Equals(nBoxId)
			select p into q
			select q.Key;
	}

	internal object GetValue(long nParameterId)
	{
		if (_idToValue.TryGetValue(nParameterId, out var value))
		{
			return value;
		}
		return null;
	}

	internal void Clear()
	{
		_idToValue.Clear();
		_idToBoxId.Clear();
		_clearedElements.Value.Clear();
	}

	internal bool Contains(long nParameterId)
	{
		return _idToValue.ContainsKey(nParameterId);
	}
}
