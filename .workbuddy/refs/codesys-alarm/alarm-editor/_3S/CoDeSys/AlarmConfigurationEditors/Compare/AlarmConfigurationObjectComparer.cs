using System;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare;

[TypeGuid("{3CDAEF77-7CB4-4F1A-BBC3-670915363A51}")]
public sealed class AlarmConfigurationObjectComparer : IObjectComparer
{
	public bool AcceptsObjectType(Type objectType, Type[] embeddedObjectTypes)
	{
		if (null != objectType && typeof(IAlarmConfigurationObject).IsAssignableFrom(objectType))
		{
			if (embeddedObjectTypes != null)
			{
				return embeddedObjectTypes.Length == 0;
			}
			return true;
		}
		return false;
	}

	public bool CheckEquality(IObject leftObject, IObject rightObject, bool bIgnoreWhitespace, bool bIgnoreComments, bool bIgnoreProperties)
	{
		return true;
	}
}
