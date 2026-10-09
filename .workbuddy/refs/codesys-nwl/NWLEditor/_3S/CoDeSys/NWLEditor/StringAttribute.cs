using _3S.CoDeSys.Core.LanguageModel;

namespace _3S.CoDeSys.NWLEditor;

internal class StringAttribute : IAttribute
{
	private string _stName;

	public string Name => _stName;

	public StringAttribute(string stName)
	{
		_stName = stName;
	}
}
