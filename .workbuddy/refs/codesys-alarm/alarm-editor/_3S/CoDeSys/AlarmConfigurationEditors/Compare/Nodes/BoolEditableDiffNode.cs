using _3S.CoDeSys.AlarmConfigurationEditors.Compare.AssignmentDescription;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;

internal sealed class BoolEditableDiffNode : EditableDiffNode
{
	private object _valueToCheckAgainstNull;

	private bool _bValueToCheckAgainstNullSet;

	internal BoolEditableDiffNode(bool bValue, ConfigurationEntry eConfigurationEntry)
		: base(bValue, eConfigurationEntry)
	{
	}

	internal BoolEditableDiffNode(bool bValue, ConfigurationEntry eConfigurationEntry, IAssignmentDescription assignmentDescription)
		: base(bValue, eConfigurationEntry, assignmentDescription)
	{
	}

	internal BoolEditableDiffNode(bool bValue, object valueToCheckAgainstNull, ConfigurationEntry eConfigurationEntry, IAssignmentDescription assignmentDescription)
		: base(bValue, eConfigurationEntry, assignmentDescription)
	{
		_valueToCheckAgainstNull = valueToCheckAgainstNull;
		_bValueToCheckAgainstNullSet = true;
	}

	public override string GetString()
	{
		if (_value == null)
		{
			return string.Empty;
		}
		if (_bValueToCheckAgainstNullSet && _valueToCheckAgainstNull == null)
		{
			return string.Empty;
		}
		if ((bool)_value)
		{
			return Strings.CompareYes_Text;
		}
		return Strings.CompareNo_Text;
	}
}
