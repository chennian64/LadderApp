using System.Collections.Generic;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmClass;

[TypeGuid("{FFB2FD22-7608-498C-87BB-092DBF42D616}")]
internal class AlarmConfigAttributeProvider : IAttributeProvider
{
	private class GenericAttribute : IAttribute
	{
		private string _stName;

		public string Name => _stName;

		internal GenericAttribute(string stName)
		{
			_stName = stName;
		}
	}

	private LList<IAttribute> _attributes = new LList<IAttribute>();

	public IEnumerable<IAttribute> ProvidedAttributes => _attributes;

	public AlarmConfigAttributeProvider()
	{
		_attributes.Add((IAttribute)(object)new GenericAttribute("AlarmManagerAdditionalData"));
		_attributes.Add((IAttribute)(object)new GenericAttribute("AlarmManagerMandatoryParameter"));
		_attributes.Add((IAttribute)(object)new GenericAttribute("analysis"));
	}
}
