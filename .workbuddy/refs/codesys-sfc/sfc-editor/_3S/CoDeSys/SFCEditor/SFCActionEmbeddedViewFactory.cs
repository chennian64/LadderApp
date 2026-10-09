#define DEBUG
using System;
using System.Diagnostics;
using _3S.CoDeSys.ActionEditor;
using _3S.CoDeSys.ActionObject;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.ProjectCompare;
using _3S.CoDeSys.SFCObject;

namespace _3S.CoDeSys.SFCEditor;

[TypeGuid("{7EBC796D-24D1-437a-8E9D-597F4CD95254}")]
public class SFCActionEmbeddedViewFactory : IEmbeddedDiffViewerFactory
{
	private static readonly ISFCImplementationObjectProvider SFC_OBJECT_PROVIDER = (ISFCImplementationObjectProvider)(object)new SFCActionImplementationObjectProvider();

	public bool AcceptsObjectType(Type objectType, Type[] embeddedObjectTypes)
	{
		if (typeof(IActionObject).IsAssignableFrom(objectType) && embeddedObjectTypes != null && embeddedObjectTypes.Length == 1)
		{
			return typeof(ISFCImplementationObject).IsAssignableFrom(embeddedObjectTypes[0]);
		}
		return false;
	}

	public IEmbeddedDiffViewer Create(int nLeftProjectHandle, Guid leftObjectGuid, int nRightProjectHandle, Guid rightObjectGuid, bool bIgnoreWhitespace, bool bIgnoreComments, bool bIgnoreProperties, string stLeftLabel, string stRightLabel)
	{
		IActionEmbeddedDiffViewer obj = APEnvironment.CreateActionEmbeddedDiffViewer();
		Debug.Assert(obj != null);
		ISFCEmbeddedDiffViewer iSFCEmbeddedDiffViewer = APEnvironment.CreateSFCEmbeddedDiffViewer();
		Debug.Assert(iSFCEmbeddedDiffViewer != null);
		iSFCEmbeddedDiffViewer.Initialize(nLeftProjectHandle, leftObjectGuid, nRightProjectHandle, rightObjectGuid, bIgnoreWhitespace, bIgnoreComments, bIgnoreProperties, stLeftLabel, stRightLabel, SFC_OBJECT_PROVIDER);
		obj.Initialize(nLeftProjectHandle, leftObjectGuid, nRightProjectHandle, rightObjectGuid, bIgnoreWhitespace, bIgnoreComments, bIgnoreProperties, stLeftLabel, stRightLabel, (IEmbeddedDiffViewer)iSFCEmbeddedDiffViewer);
		return (IEmbeddedDiffViewer)(object)obj;
	}
}
