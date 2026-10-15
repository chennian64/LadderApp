#define DEBUG
using System;
using System.Diagnostics;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.MethodEditor;
using _3S.CoDeSys.MethodObject;
using _3S.CoDeSys.ProjectCompare;
using _3S.CoDeSys.VarDeclObject;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{8FAD9360-DF04-450A-83DA-5A563F0E0226}")]
public class CFCMethodEmbeddedDiffViewFactory : IEmbeddedDiffViewerFactory
{
	private static readonly ICFCImplementationObjectProvider CFC_OBJECT_PROVIDER = new CFCMethodImplementationObjectProvider();

	public bool AcceptsObjectType(Type objectType, Type[] embeddedObjectTypes)
	{
		if (typeof(IPOUMethodObject).IsAssignableFrom(objectType) && embeddedObjectTypes != null && embeddedObjectTypes.Length == 2 && typeof(IVarDeclObject).IsAssignableFrom(embeddedObjectTypes[0]))
		{
			return typeof(ICFCImplementationObject).IsAssignableFrom(embeddedObjectTypes[1]);
		}
		return false;
	}

	public IEmbeddedDiffViewer Create(int nLeftProjectHandle, Guid leftObjectGuid, int nRightProjectHandle, Guid rightObjectGuid, bool bIgnoreWhitespace, bool bIgnoreComments, bool bIgnoreProperties, string stLeftLabel, string stRightLabel)
	{
		IMethodEmbeddedDiffViewer obj = APEnvironment.CreateMethodEmbeddedDiffViewer();
		Debug.Assert(obj != null);
		ICFCEmbeddedDiffViewer iCFCEmbeddedDiffViewer = APEnvironment.CreateCFCEmbeddedDiffViewer();
		Debug.Assert(iCFCEmbeddedDiffViewer != null);
		iCFCEmbeddedDiffViewer.Initialize(nLeftProjectHandle, leftObjectGuid, nRightProjectHandle, rightObjectGuid, bIgnoreWhitespace, bIgnoreComments, bIgnoreProperties, stLeftLabel, stRightLabel, CFC_OBJECT_PROVIDER);
		obj.Initialize(nLeftProjectHandle, leftObjectGuid, nRightProjectHandle, rightObjectGuid, bIgnoreWhitespace, bIgnoreComments, bIgnoreProperties, stLeftLabel, stRightLabel, (IEmbeddedDiffViewer)iCFCEmbeddedDiffViewer);
		return (IEmbeddedDiffViewer)(object)obj;
	}
}
