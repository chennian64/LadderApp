using System;
using _3S.CoDeSys.ProjectCompare;
using _3S.CoDeSys.SFCObject;

namespace _3S.CoDeSys.SFCEditor;

public interface ISFCEmbeddedDiffViewer : IEmbeddedDiffViewer2, IEmbeddedDiffViewer
{
	void Initialize(int nLeftProjectHandle, Guid leftObjectGuid, int nRightProjectHandle, Guid rightObjectGuid, bool bIgnoreWhitespace, bool bIgnoreComments, bool bIgnoreProperties, string stLeftLabel, string stRightLabel, ISFCImplementationObjectProvider implObjProvider);
}
