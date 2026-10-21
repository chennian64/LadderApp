#define DEBUG
using System.Diagnostics;
using System.Drawing;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.AssignmentDescription;
using _3S.CoDeSys.AlarmConfigurationObjects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;

internal sealed class HigherPrioAlarmEditableDiffNode : EditableDiffNode
{
	internal HigherPrioAlarmEditableDiffNode(object value, ConfigurationEntry eConfigurationEntry, IAssignmentDescription assignmentDescription, Icon icon)
		: base(value, eConfigurationEntry, assignmentDescription, icon)
	{
	}

	public override string GetString()
	{
		//IL_0021: Unknown result type (might be due to invalid IL or missing references)
		//IL_0027: Expected O, but got Unknown
		if (_value == null)
		{
			return string.Empty;
		}
		if (_value is IAlarm)
		{
			IAlarm val = (IAlarm)_value;
			return $"{val.ID}|{((IConfigurable)val.ObservationType).Details}";
		}
		Debug.Assert(condition: false, "HigherPrioAlarmEditableDiffNode with wrong value used");
		return "???";
	}
}
