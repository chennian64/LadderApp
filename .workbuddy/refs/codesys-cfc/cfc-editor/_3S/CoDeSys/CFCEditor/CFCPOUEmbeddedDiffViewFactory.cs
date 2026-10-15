#define DEBUG
using System;
using System.Diagnostics;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.POUEditor;
using _3S.CoDeSys.POUObject;
using _3S.CoDeSys.ProjectCompare;
using _3S.CoDeSys.VarDeclObject;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{1BEF20B9-AA7B-4962-A229-A6C821B0EA86}")]
public class CFCPOUEmbeddedDiffViewFactory : IEmbeddedDiffViewerFactory
{
	private static readonly ICFCImplementationObjectProvider CFC_OBJECT_PROVIDER = new CFCPOUImplementationObjectProvider();

	public bool AcceptsObjectType(Type objectType, Type[] embeddedObjectTypes)
	{
		if (typeof(IPOUObject).IsAssignableFrom(objectType) && embeddedObjectTypes != null && embeddedObjectTypes.Length == 2 && typeof(IVarDeclObject).IsAssignableFrom(embeddedObjectTypes[0]))
		{
			return typeof(ICFCImplementationObject).IsAssignableFrom(embeddedObjectTypes[1]);
		}
		return false;
	}

	public IEmbeddedDiffViewer Create(int nLeftProjectHandle, Guid leftObjectGuid, int nRightProjectHandle, Guid rightObjectGuid, bool bIgnoreWhitespace, bool bIgnoreComments, bool bIgnoreProperties, string stLeftLabel, string stRightLabel)
	{
		IPOUEmbeddedDiffViewer obj = APEnvironment.CreatePOUEmbeddedDiffViewer();
		Debug.Assert(obj != null);
		ICFCEmbeddedDiffViewer iCFCEmbeddedDiffViewer = APEnvironment.CreateCFCEmbeddedDiffViewer();
		Debug.Assert(iCFCEmbeddedDiffViewer != null);
		iCFCEmbeddedDiffViewer.Initialize(nLeftProjectHandle, leftObjectGuid, nRightProjectHandle, rightObjectGuid, bIgnoreWhitespace, bIgnoreComments, bIgnoreProperties, stLeftLabel, stRightLabel, CFC_OBJECT_PROVIDER);
		obj.Initialize(nLeftProjectHandle, leftObjectGuid, nRightProjectHandle, rightObjectGuid, bIgnoreWhitespace, bIgnoreComments, bIgnoreProperties, stLeftLabel, stRightLabel, (IEmbeddedDiffViewer)iCFCEmbeddedDiffViewer);
		return (IEmbeddedDiffViewer)(object)obj;
	}
}
