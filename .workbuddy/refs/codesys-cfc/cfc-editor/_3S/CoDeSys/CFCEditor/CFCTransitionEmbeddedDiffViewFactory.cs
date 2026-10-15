#define DEBUG
using System;
using System.Diagnostics;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.ProjectCompare;
using _3S.CoDeSys.TransitionEditor;
using _3S.CoDeSys.TransitionObject;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{40532C7A-922D-4EC9-B58F-1FB2FF7AFC2E}")]
public class CFCTransitionEmbeddedDiffViewFactory : IEmbeddedDiffViewerFactory
{
	private static readonly ICFCImplementationObjectProvider CFC_OBJECT_PROVIDER = new CFCTransitionImplementationObjectProvider();

	public bool AcceptsObjectType(Type objectType, Type[] embeddedObjectTypes)
	{
		if (typeof(ITransitionObject).IsAssignableFrom(objectType) && embeddedObjectTypes != null && embeddedObjectTypes.Length == 1)
		{
			return typeof(ICFCImplementationObject).IsAssignableFrom(embeddedObjectTypes[0]);
		}
		return false;
	}

	public IEmbeddedDiffViewer Create(int nLeftProjectHandle, Guid leftObjectGuid, int nRightProjectHandle, Guid rightObjectGuid, bool bIgnoreWhitespace, bool bIgnoreComments, bool bIgnoreProperties, string stLeftLabel, string stRightLabel)
	{
		ITransitionEmbeddedDiffViewer obj = APEnvironment.CreateTransitionEmbeddedDiffViewer();
		Debug.Assert(obj != null);
		ICFCEmbeddedDiffViewer iCFCEmbeddedDiffViewer = APEnvironment.CreateCFCEmbeddedDiffViewer();
		Debug.Assert(iCFCEmbeddedDiffViewer != null);
		iCFCEmbeddedDiffViewer.Initialize(nLeftProjectHandle, leftObjectGuid, nRightProjectHandle, rightObjectGuid, bIgnoreWhitespace, bIgnoreComments, bIgnoreProperties, stLeftLabel, stRightLabel, CFC_OBJECT_PROVIDER);
		obj.Initialize(nLeftProjectHandle, leftObjectGuid, nRightProjectHandle, rightObjectGuid, bIgnoreWhitespace, bIgnoreComments, bIgnoreProperties, stLeftLabel, stRightLabel, (IEmbeddedDiffViewer)iCFCEmbeddedDiffViewer);
		return (IEmbeddedDiffViewer)(object)obj;
	}
}
