namespace _3S.CoDeSys.SFCObject;

public class PropertyFlagDefinition : FlagDefinition
{
	private SFCProperty _property;

	public SFCProperty Property
	{
		get
		{
			return _property;
		}
		set
		{
			_property = value;
		}
	}

	public override bool Use
	{
		get
		{
			//IL_0007: Unknown result type (might be due to invalid IL or missing references)
			return Property.GetFlagData(_flag).Use;
		}
		set
		{
			//IL_0007: Unknown result type (might be due to invalid IL or missing references)
			Property.GetFlagData(_flag).Use = value;
		}
	}

	public override bool Declare
	{
		get
		{
			//IL_0007: Unknown result type (might be due to invalid IL or missing references)
			return Property.GetFlagData(_flag).Declare;
		}
		set
		{
			//IL_0007: Unknown result type (might be due to invalid IL or missing references)
			Property.GetFlagData(_flag).Declare = value;
		}
	}

	public PropertyFlagDefinition(Flags flag)
		: base(flag)
	{
	}//IL_0001: Unknown result type (might be due to invalid IL or missing references)

}
