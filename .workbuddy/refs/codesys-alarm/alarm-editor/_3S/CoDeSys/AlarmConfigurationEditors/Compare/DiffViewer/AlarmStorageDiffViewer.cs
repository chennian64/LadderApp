using System;
using _3S.CoDeSys.AlarmConfigurationEditors.Compare.ContentProvider;
using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.DiffViewer;

[TypeGuid("{3ED40009-1496-4699-AE49-323E430749B1}")]
public class AlarmStorageDiffViewer : IEmbeddedDiffViewerFactory
{
	public bool AcceptsObjectType(Type objectType, Type[] embeddedObjectTypes)
	{
		if (objectType != null && typeof(IAlarmStorageObject).IsAssignableFrom(objectType))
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
		AlarmStorageDiffContentProvider alarmStorageDiffContentProvider = new AlarmStorageDiffContentProvider(nLeftProjectHandle, leftObjectGuid, nRightProjectHandle, rightObjectGuid);
		obj.Initialize((IDiffGenericContentProvider)(object)alarmStorageDiffContentProvider, bIgnoreWhitespace, bIgnoreComments, bIgnoreProperties, stLeftLabel, stRightLabel);
		return (IEmbeddedDiffViewer)(object)obj;
	}
}
