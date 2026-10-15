#define DEBUG
using System;
using System.Diagnostics;
using _3S.CoDeSys.ActionEditor;
using _3S.CoDeSys.ActionObject;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{6DA9061E-CB80-4D2B-8709-A2543474938A}")]
public class CFCActionEmbeddedDiffViewFactory : IEmbeddedDiffViewerFactory
{
	private static readonly ICFCImplementationObjectProvider CFC_OBJECT_PROVIDER = new CFCActionImplementationObjectProvider();

	public bool AcceptsObjectType(Type objectType, Type[] embeddedObjectTypes)
	{
		if (typeof(IActionObject).IsAssignableFrom(objectType) && embeddedObjectTypes != null && embeddedObjectTypes.Length == 1)
		{
			return typeof(ICFCImplementationObject).IsAssignableFrom(embeddedObjectTypes[0]);
		}
		return false;
	}

	public IEmbeddedDiffViewer Create(int nLeftProjectHandle, Guid leftObjectGuid, int nRightProjectHandle, Guid rightObjectGuid, bool bIgnoreWhitespace, bool bIgnoreComments, bool bIgnoreProperties, string stLeftLabel, string stRightLabel)
	{
		IActionEmbeddedDiffViewer obj = APEnvironment.CreateActionEmbeddedDiffViewer();
		Debug.Assert(obj != null);
		ICFCEmbeddedDiffViewer iCFCEmbeddedDiffViewer = APEnvironment.CreateCFCEmbeddedDiffViewer();
		Debug.Assert(iCFCEmbeddedDiffViewer != null);
		iCFCEmbeddedDiffViewer.Initialize(nLeftProjectHandle, leftObjectGuid, nRightProjectHandle, rightObjectGuid, bIgnoreWhitespace, bIgnoreComments, bIgnoreProperties, stLeftLabel, stRightLabel, CFC_OBJECT_PROVIDER);
		obj.Initialize(nLeftProjectHandle, leftObjectGuid, nRightProjectHandle, rightObjectGuid, bIgnoreWhitespace, bIgnoreComments, bIgnoreProperties, stLeftLabel, stRightLabel, (IEmbeddedDiffViewer)iCFCEmbeddedDiffViewer);
		return (IEmbeddedDiffViewer)(object)obj;
	}
}
