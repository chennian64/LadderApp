using System.Drawing;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;

internal class TitledDiffNodeWithProvider : TitledDiffNode, IDiffGenericNodeWithProvider
{
	private IDiffGenericContentProviderBase _provider;

	public IDiffGenericContentProviderBase Provider => _provider;

	internal TitledDiffNodeWithProvider(IDiffGenericContentProviderBase provider, string stTitle, Icon icon)
		: base(stTitle, icon)
	{
		_provider = provider;
	}
}
