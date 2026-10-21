using System;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.ContentProvider;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.DiffViewer;

[TypeGuid("{7CF6668D-9079-4399-9105-0EAFD20D4886}")]
public class AlarmGroupDiffViewer : IEmbeddedDiffViewerFactory
{
	public bool AcceptsObjectType(Type objectType, Type[] embeddedObjectTypes)
	{
		if (objectType != null && typeof(IAlarmGroupObject).IsAssignableFrom(objectType))
		{
			if (embeddedObjectTypes != null)
			{
				return embeddedObjectTypes.Length == 0;
			}
			return true;
		}
		return false;
	}

	public IEmbeddedDiffViewer Create(int nLeftProjectHandle, Guid leftObjectGuid, int nRightProjectHandle, Guid rightObjectGuid, bool bIgnoreWhitespace, bool bIgnoreComments, bool bIgnoreProperties, string stLeftLabel, string stRightLabel)
	{
		IDiffGenericViewer obj = APEnvironment.CreateGenericDiffView();
		AlarmGroupDiffContentProvider alarmGroupDiffContentProvider = new AlarmGroupDiffContentProvider(nLeftProjectHandle, leftObjectGuid, nRightProjectHandle, rightObjectGuid);
		obj.Initialize((IDiffGenericContentProvider)(object)alarmGroupDiffContentProvider, bIgnoreWhitespace, bIgnoreComments, bIgnoreProperties, stLeftLabel, stRightLabel);
		return (IEmbeddedDiffViewer)(object)obj;
	}
}
