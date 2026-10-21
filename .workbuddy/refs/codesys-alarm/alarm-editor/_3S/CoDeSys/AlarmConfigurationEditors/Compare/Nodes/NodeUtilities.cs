using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.Nodes;

internal static class NodeUtilities
{
	internal static readonly string ATTRIBUTE_ACKNOWLEDGE_METHOD = "AcknowledgeMethod";

	internal static readonly string ATTRIBUTE_RELEVANT_TRANSITION = "RelevantTransition";

	internal static readonly string ATTRIBUTE_SUPPORTS_INSERT_OR_DELETE = "SupportsInsertOrDelete";

	internal static readonly string ATTRIBUTE_FILE_LIMIT_ROOT_NODE = "FileLimitRootNode";

	internal static IAcceptSingleChecker GetAcceptSingleCheckerParent(IDiffGenericNode nodeLeft, IDiffGenericViewer viewer, bool bLeftNode)
	{
		IAcceptSingleChecker acceptSingleChecker = null;
		bool flag = false;
		IDiffGenericNodePair parentNode = viewer.GetParentNode(nodeLeft);
		while (parentNode != null && !flag)
		{
			parentNode = viewer.GetParentNode(parentNode.Left);
			if (parentNode != null)
			{
				acceptSingleChecker = ((!bLeftNode) ? (parentNode.Right as IAcceptSingleChecker) : (parentNode.Left as IAcceptSingleChecker));
				flag = acceptSingleChecker != null;
			}
		}
		return acceptSingleChecker;
	}
}
