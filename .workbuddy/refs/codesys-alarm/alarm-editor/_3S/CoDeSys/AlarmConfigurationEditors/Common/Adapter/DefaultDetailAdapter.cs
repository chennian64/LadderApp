using _3S.CoDeSys.AlarmConfigurationObjects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Common.Adapter;

internal sealed class DefaultDetailAdapter : IDetailAdapter
{
	private IConfigurable _configurable;

	public string Details => _configurable.Details;

	public bool Incomplete => false;

	private DefaultDetailAdapter(IConfigurable configurable)
	{
		_ = configurable.Details;
		_configurable = configurable;
	}

	internal static IDetailAdapter CreateInstance(IConfigurable configurable)
	{
		IDetailAdapter detailAdapter = null;
		try
		{
			return new DefaultDetailAdapter(configurable);
		}
		catch (IncompleteConfigurationException)
		{
			return new IncompleteConfigurationDetailAdapter();
		}
	}
}
