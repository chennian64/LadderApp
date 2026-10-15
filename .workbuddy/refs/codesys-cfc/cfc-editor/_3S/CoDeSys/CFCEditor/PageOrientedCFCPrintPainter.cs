using System;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.Core.Printing;
using _3S.CoDeSys.OnlineUI;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.CFCEditor;

internal class PageOrientedCFCPrintPainter : IPrintPainterEx
{
	private class LocalHost : IHost
	{
		private IHost _underlying;

		private long? _pageId;

		public int ProjectHandle => _underlying.ProjectHandle;

		public Guid ObjectGuid => _underlying.ObjectGuid;

		public ICFCImplementationObject ImplementationObject => _underlying.ImplementationObject;

		public long[] SelectedPageIds
		{
			get
			{
				if (_pageId.HasValue)
				{
					return new long[1] { _pageId.Value };
				}
				return null;
			}
			set
			{
				_pageId = value[0];
			}
		}

		public OnlineState OnlineState => _underlying.OnlineState;

		public ItemType SelectedToolBoxItem => (ItemType)0;

		public ICFCRoutingImplementationObject RoutingImplementationObject
		{
			get
			{
				ICFCImplementationObject implementationObject = ImplementationObject;
				return (ICFCRoutingImplementationObject)(object)((implementationObject is ICFCRoutingImplementationObject) ? implementationObject : null);
			}
		}

		public AdviseToRoutingMode AdviseRoutingMode => AdviseToRoutingMode.None;

		public Guid? SelectedGroup
		{
			get
			{
				return null;
			}
			set
			{
			}
		}

		public ICFCCustomToolBoxItem SelectedCustomToolBoxItem => null;

		public ICFCParameterImplementationObject ParameterImplementationObject
		{
			get
			{
				ICFCImplementationObject implementationObject = ImplementationObject;
				return (ICFCParameterImplementationObject)(object)((implementationObject is ICFCParameterImplementationObject) ? implementationObject : null);
			}
		}

		internal LocalHost(IHost underlying)
		{
			if (underlying == null)
			{
				throw new ArgumentNullException("underlying");
			}
			_underlying = underlying;
		}

		public bool AttemptToModify()
		{
			return false;
		}

		public ICFCImplementationObject GetReducedImplementationObject(bool includePage)
		{
			if (SelectedPageIds == null)
			{
				return ImplementationObject;
			}
			if (SelectedPageIds.Length == 1)
			{
				ReducedCFCImplementationObjectBuilder reducedCFCImplementationObjectBuilder = new ReducedCFCImplementationObjectBuilder(SelectedPageIds[0], includePage);
				ImplementationObject.Accept((ICFCItemVisitor)(object)reducedCFCImplementationObjectBuilder);
				return (ICFCImplementationObject)(object)new ReducedCFCImplementationObject(ImplementationObject, reducedCFCImplementationObjectBuilder.Items, SelectedPageIds[0], includePage);
			}
			return (ICFCImplementationObject)(object)new ReducedCFCImplementationObject(ImplementationObject, new LList<ICFCItem>(), -1L, includePage);
		}

		public ICFCImplementationObject GetImplementationObjectFromEditor(IEditor editor)
		{
			return _underlying.GetImplementationObjectFromEditor(editor);
		}

		public void BeginCompoundAction()
		{
		}

		public void EndCompoundAction()
		{
		}

		public void PerformAction(IUndoableAction action, bool recordForUndo, bool restoreOldSelection, bool bStructuralChanges = true)
		{
		}

		public IDataObject CreateDataObject(ICFCItem[] items, string format)
		{
			return _underlying.CreateDataObject(items, format);
		}

		public ICFCItem[] ExtractFromDataObject(IDataObject dataObject, string format)
		{
			return _underlying.ExtractFromDataObject(dataObject, format);
		}

		public ItemType ToolBoxItemFromDataObject(IDataObject dataObject)
		{
			//IL_0007: Unknown result type (might be due to invalid IL or missing references)
			return _underlying.ToolBoxItemFromDataObject(dataObject);
		}

		public void SelectPointerTool()
		{
		}

		public void PerformActions(ICommandExecutor executor, bool bRecordForUndo, bool restoreOldSelection)
		{
		}

		public void RaiseSelectionChanged(CFCSelectionChangedEventArgs e)
		{
			throw new NotImplementedException();
		}

		public ICFCImplementationObject GetNeutralImplementationObject()
		{
			return null;
		}
	}

	private int _page;

	private IHost _host;

	public PageOrientedCFCPrintPainter(IHost host)
	{
		if (host == null)
		{
			throw new ArgumentNullException("host");
		}
		_host = new LocalHost(host);
	}

	public bool PrintPage(IPrintContext ctx, out int nConsumedHeight)
	{
		if (ctx.ThisPageRect.Height < ctx.FullPageRect.Height)
		{
			nConsumedHeight = ctx.ThisPageRect.Height;
			return true;
		}
		LList<ICFCPage> lList = new LList<ICFCPage>(Common.GetPages(_host.ImplementationObject));
		_host.SelectedPageIds = new long[1] { ((ICFCItem)lList[_page]).Id };
		CFCGfxEdControl cFCGfxEdControl = new CFCGfxEdControl();
		GfxEdAdapter gfxEdAdapter = new GfxEdAdapter(_host, cFCGfxEdControl, bPrintMode: true, bPaintRoutingButton: false, readOnly: false);
		gfxEdAdapter.PrintImplementationObject = _host.RoutingImplementationObject;
		gfxEdAdapter.Reload();
		gfxEdAdapter.RefillConnectionColorTable(Common.GetPageConnections(gfxEdAdapter, ctx.ThisPageRect), bIncludeColorMapping: true);
		GfxEdPrint gfxEdPrint = new GfxEdPrint(gfxEdAdapter.Control);
		float val = (float)ctx.ThisPageRect.Width / (float)cFCGfxEdControl.CanvasSize.Width;
		float val2 = (float)ctx.ThisPageRect.Height / (float)cFCGfxEdControl.CanvasSize.Height;
		gfxEdPrint.PrintPage(scaleFactor: cFCGfxEdControl.ZoomFactor = Math.Min(val, val2), g: ctx.Graphics, pageRect: ctx.ThisPageRect, nConsumedHeight: out nConsumedHeight);
		return ++_page < lList.Count;
	}

	private ICFCConnection[] GetPageConnections(GfxEdAdapter adapter, Rectangle filterRect)
	{
		ConnectionRoutingVisitor connectionRoutingVisitor = new ConnectionRoutingVisitor(adapter, filterRect);
		_host.ImplementationObject.Accept((ICFCItemVisitor)(object)connectionRoutingVisitor);
		if (connectionRoutingVisitor.Connections == null)
		{
			return new LList<ICFCConnection>().ToArray();
		}
		return connectionRoutingVisitor.Connections;
	}
}
