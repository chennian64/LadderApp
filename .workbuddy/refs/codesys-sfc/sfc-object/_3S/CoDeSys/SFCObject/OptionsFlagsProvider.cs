using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCObject;

internal class OptionsFlagsProvider : FlagsProvider
{
	private LList<OptionFlagDefinition> _flags;

	public override int Count => _flags.Count;

	public override FlagDefinition this[int idx] => _flags[idx];

	public OptionsFlagsProvider()
	{
		_flags = new LList<OptionFlagDefinition>();
		_flags.Add(new OptionFlagDefinition((Flags)1));
		_flags.Add(new OptionFlagDefinition((Flags)2));
		_flags.Add(new OptionFlagDefinition((Flags)5));
		_flags.Add(new OptionFlagDefinition((Flags)0));
		_flags.Add(new OptionFlagDefinition((Flags)7));
		_flags.Add(new OptionFlagDefinition((Flags)8));
		_flags.Add(new OptionFlagDefinition((Flags)3));
		_flags.Add(new OptionFlagDefinition((Flags)4));
		_flags.Add(new OptionFlagDefinition((Flags)6));
		_flags.Add(new OptionFlagDefinition((Flags)9));
		_flags.Add(new OptionFlagDefinition((Flags)10));
		_flags.Add(new OptionFlagDefinition((Flags)11));
		if (Common.UseAnalyzationFeature)
		{
			_flags.Add(new OptionFlagDefinition((Flags)13));
			_flags.Add(new OptionFlagDefinition((Flags)14));
		}
	}

	public override bool GetWriteCopy()
	{
		return true;
	}

	public void Flush()
	{
		foreach (OptionFlagDefinition flag in _flags)
		{
			flag.Flush();
		}
	}
}
