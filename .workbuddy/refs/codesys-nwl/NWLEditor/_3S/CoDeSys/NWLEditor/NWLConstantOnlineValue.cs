namespace _3S.CoDeSys.NWLEditor;

internal class NWLConstantOnlineValue : AbstractNWLOnlineValue
{
	public override NWLOnlineValueType Type => NWLOnlineValueType.typeBool;

	public override INWLOnlineValue WiredOr => null;

	public override bool Valid
	{
		get
		{
			return true;
		}
		set
		{
		}
	}

	public override FlowControlState FlowState
	{
		get
		{
			return FlowControlState.Monitored;
		}
		set
		{
			base.FlowState = value;
		}
	}

	public NWLConstantOnlineValue(uint value)
	{
		_value = value;
	}
}
