namespace _3S.CoDeSys.SFCObject;

public class OptionFlagDefinition : FlagDefinition
{
	private bool _bUse;

	private bool _bDeclare;

	private bool _bUseModified;

	private bool _bDeclareModified;

	public override bool Use
	{
		get
		{
			//IL_0010: Unknown result type (might be due to invalid IL or missing references)
			if (_bUseModified)
			{
				return _bUse;
			}
			return OptionsHelper.GetFlagUse(_flag);
		}
		set
		{
			_bUse = value;
			_bUseModified = true;
		}
	}

	public override bool Declare
	{
		get
		{
			//IL_0010: Unknown result type (might be due to invalid IL or missing references)
			if (_bDeclareModified)
			{
				return _bDeclare;
			}
			return OptionsHelper.GetFlagDeclare(_flag);
		}
		set
		{
			_bDeclare = value;
			_bDeclareModified = true;
		}
	}

	public OptionFlagDefinition(Flags flag)
		: base(flag)
	{
	}//IL_0001: Unknown result type (might be due to invalid IL or missing references)


	public void Flush()
	{
		//IL_0009: Unknown result type (might be due to invalid IL or missing references)
		//IL_0022: Unknown result type (might be due to invalid IL or missing references)
		if (_bUseModified)
		{
			OptionsHelper.SetFlagUse(_flag, _bUse);
		}
		if (_bDeclareModified)
		{
			OptionsHelper.SetFlagDeclare(_flag, _bDeclare);
		}
		_bUseModified = false;
		_bDeclareModified = false;
	}
}
