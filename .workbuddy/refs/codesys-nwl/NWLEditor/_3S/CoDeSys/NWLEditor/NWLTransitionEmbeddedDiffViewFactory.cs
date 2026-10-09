#define DEBUG
using System;
using System.Diagnostics;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.ProjectCompare;
using _3S.CoDeSys.TransitionEditor;
using _3S.CoDeSys.TransitionObject;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{C8471DCB-1AFB-4072-B924-A1074A780196}")]
public class NWLTransitionEmbeddedDiffViewFactory : IEmbeddedDiffViewerFactory
{
	private static readonly INWLImplementationObjectProvider NWL_OBJECT_PROVIDER = (INWLImplementationObjectProvider)(object)new NWLTransitionImplementationObjectProvider();

	public bool AcceptsObjectType(Type objectType, Type[] embeddedObjectTypes)
	{
		if (typeof(ITransitionObject).IsAssignableFrom(objectType) && embeddedObjectTypes != null && embeddedObjectTypes.Length == 1)
		{
			return typeof(INWLImplementationObject).IsAssignableFrom(embeddedObjectTypes[0]);
		}
		return false;
	}

	public IEmbeddedDiffViewer Create(int nLeftProjectHandle, Guid leftObjectGuid, int nRightProjectHandle, Guid rightObjectGuid, bool bIgnoreWhitespace, bool bIgnoreComments, bool bIgnoreProperties, string stLeftLabel, string stRightLabel)
	{
		ITransitionEmbeddedDiffViewer obj = APEnvironment.CreateTransitionEmbeddedDiffViewer();
		Debug.Assert(obj != null);
		INWLEmbeddedDiffViewer iNWLEmbeddedDiffViewer = APEnvironment.CreateNWLEmbeddedDiffViewer();
		Debug.Assert(iNWLEmbeddedDiffViewer != null);
		iNWLEmbeddedDiffViewer.Initialize(nLeftProjectHandle, leftObjectGuid, nRightProjectHandle, rightObjectGuid, bIgnoreWhitespace, bIgnoreComments, bIgnoreProperties, stLeftLabel, stRightLabel, NWL_OBJECT_PROVIDER);
		obj.Initialize(nLeftProjectHandle, leftObjectGuid, nRightProjectHandle, rightObjectGuid, bIgnoreWhitespace, bIgnoreComments, bIgnoreProperties, stLeftLabel, stRightLabel, (IEmbeddedDiffViewer)iNWLEmbeddedDiffViewer);
		return (IEmbeddedDiffViewer)(object)obj;
	}
}
