using System;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.CFCEditor;

public interface ICFCEmbeddedDiffViewer : IEmbeddedDiffViewer2, IEmbeddedDiffViewer
{
	void Initialize(int nLeftProjectHandle, Guid leftObjectGuid, int nRightProjectHandle, Guid rightObjectGuid, bool bIgnoreWhitespace, bool bIgnoreComments, bool bIgnoreProperties, string stLeftLabel, string stRightLabel, ICFCImplementationObjectProvider implProvider);
}
