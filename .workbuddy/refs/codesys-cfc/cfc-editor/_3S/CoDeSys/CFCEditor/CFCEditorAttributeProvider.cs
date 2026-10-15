using System.Collections.Generic;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{68EF1932-F622-4FFD-B910-C933459E3B76}")]
internal class CFCEditorAttributeProvider : IAttributeProvider
{
	private LList<IAttribute> _attributes = new LList<IAttribute>();

	public static readonly CheckedStringAttribute ATTRIBUTE_PARAMETER_CATEGORY = new CheckedStringAttribute("parameterCategory", Strings.ParameterCategoryDescription, null, (AttributeScope)1);

	public static readonly CheckedStringAttribute ATTRIBUTE_PARAMETER_UNIT = new CheckedStringAttribute("parameterUnit", Strings.ParameterUnitDescription, null, (AttributeScope)1);

	public static readonly CheckedStringAttribute ATTRIBUTE_PARAMETER_MIN = new CheckedStringAttribute("parameterMinValue", Strings.ParameterMinDescription, null, (AttributeScope)1);

	public static readonly CheckedStringAttribute ATTRIBUTE_PARAMETER_MAX = new CheckedStringAttribute("parameterMaxValue", Strings.ParameterMaxDescription, null, (AttributeScope)1);

	public static readonly CheckedStringAttribute ATTRIBUTE_PIN_PRESENTATION_ORDER_INPUTS = new CheckedStringAttribute("pin_presentation_order_inputs", Strings.AttributePinPresentationOrderInputs_Description, null, (AttributeScope)2);

	public static readonly CheckedStringAttribute ATTRIBUTE_PIN_PRESENTATION_ORDER_OUTPUTS = new CheckedStringAttribute("pin_presentation_order_outputs", Strings.AttributePinPresentationOrderOutputs_Description, null, (AttributeScope)2);

	public IEnumerable<IAttribute> ProvidedAttributes => _attributes;

	public CFCEditorAttributeProvider()
	{
		_attributes.Add((IAttribute)(object)ATTRIBUTE_PARAMETER_CATEGORY);
		_attributes.Add((IAttribute)(object)ATTRIBUTE_PARAMETER_UNIT);
		_attributes.Add((IAttribute)(object)ATTRIBUTE_PARAMETER_MIN);
		_attributes.Add((IAttribute)(object)ATTRIBUTE_PARAMETER_MAX);
		_attributes.Add((IAttribute)(object)ATTRIBUTE_PIN_PRESENTATION_ORDER_INPUTS);
		_attributes.Add((IAttribute)(object)ATTRIBUTE_PIN_PRESENTATION_ORDER_OUTPUTS);
	}
}
