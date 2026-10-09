using _3S.CoDeSys.Core.LanguageModel;

namespace _3S.CoDeSys.SFCObject;

internal class GenericAttribute : IAttribute
{
	private string _name;

	public string Name => _name;

	public GenericAttribute(string name)
	{
		_name = name;
	}
}
