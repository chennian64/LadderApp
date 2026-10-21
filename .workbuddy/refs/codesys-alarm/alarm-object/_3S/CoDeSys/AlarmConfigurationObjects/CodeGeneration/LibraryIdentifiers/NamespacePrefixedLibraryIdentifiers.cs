namespace _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration.LibraryIdentifiers;

internal sealed class NamespacePrefixedLibraryIdentifiers : ILibraryIdentifiers
{
	private ILibraryIdentifiers _base = new PublishSymbolsLibraryIdentifiers();

	private string _stPrefix;

	public string AlarmState => _stPrefix + _base.AlarmState;

	public string ExpressionObservationType => _stPrefix + _base.ExpressionObservationType;

	public string ChangeObservationType => _stPrefix + _base.ChangeObservationType;

	public string ValueTypeBundle => _stPrefix + _base.ValueTypeBundle;

	public string AlarmStorageRow => _stPrefix + _base.AlarmStorageRow;

	public string LatchVariable => _stPrefix + _base.LatchVariable;

	public string PlaceholderInfo => _stPrefix + _base.PlaceholderInfo;

	public string AlarmGlobals => _stPrefix + _base.AlarmGlobals;

	internal NamespacePrefixedLibraryIdentifiers()
	{
		if (CompilerVersions.GE_V35_6)
		{
			_stPrefix = "AlarmManager.";
		}
		else
		{
			_stPrefix = string.Empty;
		}
	}
}
