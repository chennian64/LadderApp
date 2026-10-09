using System.Collections.Generic;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{7339C960-A050-4390-9C19-C23D813BDD95}")]
internal class NWLEditorAttributeProvider : IAttributeProvider
{
	private LList<IAttribute> _attributes = new LList<IAttribute>();

	public static readonly CheckedStringAttribute ATTRIBUTE_PIN_GROUP = new CheckedStringAttribute("pingroup", Strings.AttributePinGroupDesc, null, (AttributeScope)1);

	public static readonly StringAttribute ATTRIBUTE_DATA_FLOW = new StringAttribute("dataflow");

	public IEnumerable<IAttribute> ProvidedAttributes => _attributes;

	public NWLEditorAttributeProvider()
	{
		_attributes.Add((IAttribute)(object)ATTRIBUTE_PIN_GROUP);
		_attributes.Add((IAttribute)(object)ATTRIBUTE_DATA_FLOW);
	}
}
