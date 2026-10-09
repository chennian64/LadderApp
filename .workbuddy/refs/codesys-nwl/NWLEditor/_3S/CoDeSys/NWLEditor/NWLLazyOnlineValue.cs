using System;
using _3S.CoDeSys.Core.LanguageModel;

namespace _3S.CoDeSys.NWLEditor;

public class NWLLazyOnlineValue : INWLOnlineValue
{
	public FlowControlState FlowState
	{
		get
		{
			return FlowControlState.Monitored;
		}
		set
		{
		}
	}

	public NWLOnlineValueType Type => NWLOnlineValueType.typeUnknown;

	public bool Valid => false;

	public uint? Value => 0u;

	public IVarRef VarRef => null;

	public INWLOnlineValue WiredOr
	{
		get
		{
			return null;
		}
		set
		{
		}
	}

	public event EventHandler<LazyResolvedEventArgs> LazyResolved;

	public override int GetHashCode()
	{
		return Value.GetHashCode() ^ Type.GetHashCode() ^ Valid.GetHashCode() ^ FlowState.GetHashCode();
	}

	public override bool Equals(object obj)
	{
		if (!(obj is NWLLazyOnlineValue nWLLazyOnlineValue))
		{
			return false;
		}
		uint value = Value.Value;
		uint? value2 = nWLLazyOnlineValue.Value;
		if (value == value2.GetValueOrDefault() && value2.HasValue && Type == nWLLazyOnlineValue.Type && Valid == nWLLazyOnlineValue.Valid)
		{
			return FlowState == nWLLazyOnlineValue.FlowState;
		}
		return false;
	}

	public void RaiseLazyResolved(LazyResolvedEventArgs e)
	{
		this.LazyResolved?.Invoke(this, e);
	}
}
