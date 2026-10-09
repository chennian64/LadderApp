using System.Collections.Generic;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCObject;

[TypeGuid("{A0CA32B6-4576-446A-BB09-A2E25911C98A}")]
internal class SFCAtrributeProvider : IAttributeProvider
{
	private LList<IAttribute> _attributes = new LList<IAttribute>();

	public IEnumerable<IAttribute> ProvidedAttributes => _attributes;

	public SFCAtrributeProvider()
	{
		string[] array = new string[13]
		{
			"sfc-variable", "InitStep", "Name", "Comment", "Exclude", "Symbol", "Qualifier", "Parallel", "MinTime", "MaxTime",
			"MainAction", "EntryAction", "ExitAction"
		};
		foreach (string name in array)
		{
			_attributes.Add((IAttribute)(object)new GenericAttribute(name));
		}
	}
}
