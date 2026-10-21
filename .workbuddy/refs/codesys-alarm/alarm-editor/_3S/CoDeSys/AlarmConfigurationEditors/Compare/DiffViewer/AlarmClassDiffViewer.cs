using System;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.ContentProvider;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.DiffViewer;

[TypeGuid("{B1A8A09D-5E41-45D6-9600-A15F2EF76963}")]
public class AlarmClassDiffViewer : IEmbeddedDiffViewerFactory
{
	public bool AcceptsObjectType(Type objectType, Type[] embeddedObjectTypes)
	{
		if (objectType != null && typeof(IAlarmClassObject).IsAssignableFrom(objectType))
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
		AlarmClassDiffContentProvider alarmClassDiffContentProvider = new AlarmClassDiffContentProvider(nLeftProjectHandle, leftObjectGuid, nRightProjectHandle, rightObjectGuid);
		obj.Initialize((IDiffGenericContentProvider)(object)alarmClassDiffContentProvider, bIgnoreWhitespace, bIgnoreComments, bIgnoreProperties, stLeftLabel, stRightLabel);
		return (IEmbeddedDiffViewer)(object)obj;
	}
}
