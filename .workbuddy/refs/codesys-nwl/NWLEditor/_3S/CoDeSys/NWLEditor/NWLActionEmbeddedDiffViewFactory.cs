#define DEBUG
using System;
using System.Diagnostics;
using _3S.CoDeSys.ActionEditor;
using _3S.CoDeSys.ActionObject;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{A4BEB5D9-32E0-4a95-B24B-482AF2B8D46C}")]
public class NWLActionEmbeddedDiffViewFactory : IEmbeddedDiffViewerFactory
{
	private static readonly INWLImplementationObjectProvider NWL_OBJECT_PROVIDER = (INWLImplementationObjectProvider)(object)new NWLActionImplementationObjectProvider();

	public bool AcceptsObjectType(Type objectType, Type[] embeddedObjectTypes)
	{
		if (typeof(IActionObject).IsAssignableFrom(objectType) && embeddedObjectTypes != null && embeddedObjectTypes.Length == 1)
		{
			return typeof(INWLImplementationObject).IsAssignableFrom(embeddedObjectTypes[0]);
		}
		return false;
	}

	public IEmbeddedDiffViewer Create(int nLeftProjectHandle, Guid leftObjectGuid, int nRightProjectHandle, Guid rightObjectGuid, bool bIgnoreWhitespace, bool bIgnoreComments, bool bIgnoreProperties, string stLeftLabel, string stRightLabel)
	{
		IActionEmbeddedDiffViewer obj = APEnvironment.CreateActionEmbeddedDiffViewer();
		Debug.Assert(obj != null);
		INWLEmbeddedDiffViewer iNWLEmbeddedDiffViewer = APEnvironment.CreateNWLEmbeddedDiffViewer();
		Debug.Assert(iNWLEmbeddedDiffViewer != null);
		iNWLEmbeddedDiffViewer.Initialize(nLeftProjectHandle, leftObjectGuid, nRightProjectHandle, rightObjectGuid, bIgnoreWhitespace, bIgnoreComments, bIgnoreProperties, stLeftLabel, stRightLabel, NWL_OBJECT_PROVIDER);
		obj.Initialize(nLeftProjectHandle, leftObjectGuid, nRightProjectHandle, rightObjectGuid, bIgnoreWhitespace, bIgnoreComments, bIgnoreProperties, stLeftLabel, stRightLabel, (IEmbeddedDiffViewer)iNWLEmbeddedDiffViewer);
		return (IEmbeddedDiffViewer)(object)obj;
	}
}
