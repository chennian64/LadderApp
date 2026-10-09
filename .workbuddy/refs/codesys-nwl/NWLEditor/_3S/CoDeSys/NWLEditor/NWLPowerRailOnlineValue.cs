namespace _3S.CoDeSys.NWLEditor;

internal class NWLPowerRailOnlineValue : NWLConstantOnlineValue
{
	public override FlowControlState FlowState
	{
		get
		{
			return FlowControlState.FlowReached;
		}
		set
		{
		}
	}

	public NWLPowerRailOnlineValue()
		: base(1u)
	{
	}
}
