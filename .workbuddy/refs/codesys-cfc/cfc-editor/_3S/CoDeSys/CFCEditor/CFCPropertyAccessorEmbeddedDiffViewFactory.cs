#define DEBUG
using System;
using System.Diagnostics;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.ProjectCompare;
using _3S.CoDeSys.PropertyEditor;
using _3S.CoDeSys.PropertyObject;
using _3S.CoDeSys.VarDeclObject;

namespace _3S.CoDeSys.CFCEditor;

[TypeGuid("{00A2CC29-714C-430A-83E8-435480CB818F}")]
public class CFCPropertyAccessorEmbeddedDiffViewFactory : IEmbeddedDiffViewerFactory
{
	private static readonly ICFCImplementationObjectProvider CFC_OBJECT_PROVIDER = new CFCPropertyAccessorImplementationObjectProvider();

	public bool AcceptsObjectType(Type objectType, Type[] embeddedObjectTypes)
	{
		if (typeof(IPropertyAccessorObject).IsAssignableFrom(objectType) && embeddedObjectTypes != null && embeddedObjectTypes.Length == 2 && typeof(IVarDeclObject).IsAssignableFrom(embeddedObjectTypes[0]))
		{
			return typeof(ICFCImplementationObject).IsAssignableFrom(embeddedObjectTypes[1]);
		}
		return false;
	}

	public IEmbeddedDiffViewer Create(int nLeftProjectHandle, Guid leftObjectGuid, int nRightProjectHandle, Guid rightObjectGuid, bool bIgnoreWhitespace, bool bIgnoreComments, bool bIgnoreProperties, string stLeftLabel, string stRightLabel)
	{
		IPropertyAccessorEmbeddedDiffViewer obj = APEnvironment.CreatePropertyAccessorEmbeddedDiffViewer();
		Debug.Assert(obj != null);
		ICFCEmbeddedDiffViewer iCFCEmbeddedDiffViewer = APEnvironment.CreateCFCEmbeddedDiffViewer();
		Debug.Assert(iCFCEmbeddedDiffViewer != null);
		iCFCEmbeddedDiffViewer.Initialize(nLeftProjectHandle, leftObjectGuid, nRightProjectHandle, rightObjectGuid, bIgnoreWhitespace, bIgnoreComments, bIgnoreProperties, stLeftLabel, stRightLabel, CFC_OBJECT_PROVIDER);
		obj.Initialize(nLeftProjectHandle, leftObjectGuid, nRightProjectHandle, rightObjectGuid, bIgnoreWhitespace, bIgnoreComments, bIgnoreProperties, stLeftLabel, stRightLabel, (IEmbeddedDiffViewer)iCFCEmbeddedDiffViewer);
		return (IEmbeddedDiffViewer)(object)obj;
	}
}
