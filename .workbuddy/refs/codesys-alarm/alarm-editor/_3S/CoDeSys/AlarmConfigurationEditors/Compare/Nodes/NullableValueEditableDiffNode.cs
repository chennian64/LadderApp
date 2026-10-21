using System.Drawing;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.AssignmentDescription;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;

internal sealed class NullableValueEditableDiffNode : EditableDiffNode
{
	private object _valueToCheckAgainstNull;

	internal NullableValueEditableDiffNode(object value, object valueToCheckAgainstNull, ConfigurationEntry eConfigurationEntry, IAssignmentDescription assignmentDescription)
		: base(value, eConfigurationEntry, assignmentDescription, null)
	{
		_valueToCheckAgainstNull = valueToCheckAgainstNull;
	}

	internal NullableValueEditableDiffNode(object value, object valueToCheckAgainstNull, ConfigurationEntry eConfigurationEntry, IAssignmentDescription assignmentDescription, Icon icon)
		: base(value, eConfigurationEntry, assignmentDescription, icon)
	{
		_valueToCheckAgainstNull = valueToCheckAgainstNull;
	}

	public override string GetString()
	{
		if (_valueToCheckAgainstNull == null)
		{
			return string.Empty;
		}
		return base.GetString();
	}
}
