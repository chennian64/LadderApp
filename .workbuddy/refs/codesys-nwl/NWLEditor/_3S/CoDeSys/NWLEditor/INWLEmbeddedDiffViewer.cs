using System;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.NWLEditor;

public interface INWLEmbeddedDiffViewer : IEmbeddedDiffViewer
{
	void Initialize(int nLeftProjectHandle, Guid leftObjectGuid, int nRightProjectHandle, Guid rightObjectGuid, bool bIgnoreWhitespace, bool bIgnoreComments, bool bIgnoreProperties, string stLeftLabel, string stRightLabel, INWLImplementationObjectProvider implObjProvider);
}
