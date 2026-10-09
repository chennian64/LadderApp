using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

public class OnlineValuesTable
{
	private LDictionary<long, uint?> _values;

	private LDictionary<long, bool> _valids;

	private LDictionary<long, FlowControlState> _flowStates;

	public OnlineValuesTable()
	{
		_values = new LDictionary<long, uint?>();
		_valids = new LDictionary<long, bool>();
		_flowStates = new LDictionary<long, FlowControlState>();
	}

	public void Clear()
	{
		_values.Clear();
		_valids.Clear();
		_flowStates.Clear();
	}

	public void AddValue(long lKey, uint? value)
	{
		if (lKey != -1)
		{
			_values.Add(lKey, value);
		}
	}

	public void AddValid(long lKey, bool bValid)
	{
		if (lKey != -1)
		{
			_valids.Add(lKey, bValid);
		}
	}

	public void AddFlowState(long lKey, FlowControlState state)
	{
		if (lKey != -1)
		{
			_flowStates.Add(lKey, state);
		}
	}

	public bool ValueExists(long lId)
	{
		return _values.ContainsKey(lId);
	}

	public bool ValidExists(long lId)
	{
		return _valids.ContainsKey(lId);
	}

	public bool FlowStateExists(long lId)
	{
		return _flowStates.ContainsKey(lId);
	}

	public uint? GetValue(long lId)
	{
		if (_values.TryGetValue(lId, out var value))
		{
			return value;
		}
		return null;
	}

	public bool GetValid(long lId)
	{
		if (_valids.TryGetValue(lId, out var value))
		{
			return value;
		}
		return false;
	}

	public FlowControlState? GetFlowControlState(long lId)
	{
		if (_flowStates.TryGetValue(lId, out var value))
		{
			return value;
		}
		return null;
	}
}
