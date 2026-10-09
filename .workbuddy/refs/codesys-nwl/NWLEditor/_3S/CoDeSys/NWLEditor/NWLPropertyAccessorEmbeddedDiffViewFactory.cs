#define DEBUG
using System;
using System.Diagnostics;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.ProjectCompare;
using _3S.CoDeSys.PropertyEditor;
using _3S.CoDeSys.PropertyObject;
using _3S.CoDeSys.VarDeclObject;

namespace _3S.CoDeSys.NWLEditor;

[TypeGuid("{433D0242-486B-475b-B02C-BAEF5E22F99C}")]
public class NWLPropertyAccessorEmbeddedDiffViewFactory : IEmbeddedDiffViewerFactory
{
	private static readonly INWLImplementationObjectProvider NWL_OBJECT_PROVIDER = (INWLImplementationObjectProvider)(object)new NWLAccessorImplementationObjectProvider();

	public bool AcceptsObjectType(Type objectType, Type[] embeddedObjectTypes)
	{
		if (typeof(IPropertyAccessorObject).IsAssignableFrom(objectType) && embeddedObjectTypes != null && embeddedObjectTypes.Length == 2 && typeof(IVarDeclObject).IsAssignableFrom(embeddedObjectTypes[0]))
		{
			return typeof(INWLImplementationObject).IsAssignableFrom(embeddedObjectTypes[1]);
		}
		return false;
	}

	public IEmbeddedDiffViewer Create(int nLeftProjectHandle, Guid leftObjectGuid, int nRightProjectHandle, Guid rightObjectGuid, bool bIgnoreWhitespace, bool bIgnoreComments, bool bIgnoreProperties, string stLeftLabel, string stRightLabel)
	{
		IPropertyAccessorEmbeddedDiffViewer obj = APEnvironment.CreatePropertyAccessorEmbeddedDiffViewer();
		Debug.Assert(obj != null);
		INWLEmbeddedDiffViewer iNWLEmbeddedDiffViewer = APEnvironment.CreateNWLEmbeddedDiffViewer();
		Debug.Assert(iNWLEmbeddedDiffViewer != null);
		iNWLEmbeddedDiffViewer.Initialize(nLeftProjectHandle, leftObjectGuid, nRightProjectHandle, rightObjectGuid, bIgnoreWhitespace, bIgnoreComments, bIgnoreProperties, stLeftLabel, stRightLabel, NWL_OBJECT_PROVIDER);
		obj.Initialize(nLeftProjectHandle, leftObjectGuid, nRightProjectHandle, rightObjectGuid, bIgnoreWhitespace, bIgnoreComments, bIgnoreProperties, stLeftLabel, stRightLabel, (IEmbeddedDiffViewer)iNWLEmbeddedDiffViewer);
		return (IEmbeddedDiffViewer)(object)obj;
	}
}
