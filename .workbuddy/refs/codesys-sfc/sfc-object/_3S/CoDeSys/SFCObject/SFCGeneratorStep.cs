namespace _3S.CoDeSys.SFCObject;

internal class SFCGeneratorStep
{
	private string _stCondition;

	private string _stActivation;

	private string _stDeactivation;

	public string Condition
	{
		get
		{
			return _stCondition;
		}
		set
		{
			_stCondition = value;
		}
	}

	public string Activation
	{
		get
		{
			return _stActivation;
		}
		set
		{
			_stActivation = value;
		}
	}

	public string Deactivation
	{
		get
		{
			return _stDeactivation;
		}
		set
		{
			_stDeactivation = value;
		}
	}
}
