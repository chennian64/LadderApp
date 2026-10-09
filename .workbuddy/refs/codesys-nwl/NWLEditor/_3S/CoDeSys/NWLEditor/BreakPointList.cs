using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

public class BreakPointList
{
	private LDictionary<long, BreakpointRect> _rBreakpoints = new LDictionary<long, BreakpointRect>();

	public LList<BreakpointRect> List()
	{
		LList<BreakpointRect> lList = new LList<BreakpointRect>();
		foreach (BreakpointRect value in _rBreakpoints.Values)
		{
			if (!lList.Contains(value))
			{
				lList.Add(value);
			}
		}
		return lList;
	}

	public void AddBreakpointRect(long id, BreakpointRect bpRect)
	{
		_rBreakpoints.Add(id, bpRect);
	}

	public void RemoveBreakpointRect(long id)
	{
		_rBreakpoints.Remove(id);
	}

	public void RemoveAllBreakpointRect()
	{
		_rBreakpoints.Clear();
	}

	public void SetBreakpointEnable(long id, bool bEnable)
	{
		if (_rBreakpoints.TryGetValue(id, out var value))
		{
			value.Enable = bEnable;
		}
	}

	public BreakpointRect GetBreakpoint(long id)
	{
		if (!_rBreakpoints.TryGetValue(id, out var value))
		{
			return null;
		}
		return value;
	}
}
