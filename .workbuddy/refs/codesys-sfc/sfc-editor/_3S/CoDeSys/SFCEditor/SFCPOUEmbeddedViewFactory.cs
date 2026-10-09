#define DEBUG
using System;
using System.Diagnostics;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.POUEditor;
using _3S.CoDeSys.POUObject;
using _3S.CoDeSys.ProjectCompare;
using _3S.CoDeSys.SFCObject;
using _3S.CoDeSys.VarDeclObject;

namespace _3S.CoDeSys.SFCEditor;

[TypeGuid("{B9843FDB-6828-4152-AD02-6A62CED42950}")]
public class SFCPOUEmbeddedViewFactory : IEmbeddedDiffViewerFactory
{
	private static readonly ISFCImplementationObjectProvider SFC_OBJECT_PROVIDER = (ISFCImplementationObjectProvider)(object)new SFCPOUImplementationObjectProvider();

	public bool AcceptsObjectType(Type objectType, Type[] embeddedObjectTypes)
	{
		if (typeof(IPOUObject).IsAssignableFrom(objectType) && embeddedObjectTypes != null && embeddedObjectTypes.Length == 2 && typeof(IVarDeclObject).IsAssignableFrom(embeddedObjectTypes[0]))
		{
			return typeof(ISFCImplementationObject).IsAssignableFrom(embeddedObjectTypes[1]);
		}
		return false;
	}

	public IEmbeddedDiffViewer Create(int nLeftProjectHandle, Guid leftObjectGuid, int nRightProjectHandle, Guid rightObjectGuid, bool bIgnoreWhitespace, bool bIgnoreComments, bool bIgnoreProperties, string stLeftLabel, string stRightLabel)
	{
		IPOUEmbeddedDiffViewer obj = APEnvironment.CreatePOUEmbeddedDiffViewer();
		Debug.Assert(obj != null);
		ISFCEmbeddedDiffViewer iSFCEmbeddedDiffViewer = APEnvironment.CreateSFCEmbeddedDiffViewer();
		Debug.Assert(iSFCEmbeddedDiffViewer != null);
		iSFCEmbeddedDiffViewer.Initialize(nLeftProjectHandle, leftObjectGuid, nRightProjectHandle, rightObjectGuid, bIgnoreWhitespace, bIgnoreComments, bIgnoreProperties, stLeftLabel, stRightLabel, SFC_OBJECT_PROVIDER);
		obj.Initialize(nLeftProjectHandle, leftObjectGuid, nRightProjectHandle, rightObjectGuid, bIgnoreWhitespace, bIgnoreComments, bIgnoreProperties, stLeftLabel, stRightLabel, (IEmbeddedDiffViewer)iSFCEmbeddedDiffViewer);
		return (IEmbeddedDiffViewer)(object)obj;
	}
}
