namespace _3S.CoDeSys.AlarmConfigurationEditors.Common.Adapter;

internal sealed class IncompleteConfigurationDetailAdapter : IDetailAdapter
{
	public string Details => Strings.ConfigurationIncomplete_Text;

	public bool Incomplete => true;
}
