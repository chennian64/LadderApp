using System;
using System.ComponentModel;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class ProgressControl : UserControl
{
	private bool _bAborting;

	private string _stUnit;

	private IContainer components;

	private Label _lblElement;

	private Label _lblTask;

	private LinkLabel _linkLabelAbort;

	private ProgressBar _progressBar;

	[Browsable(true)]
	public bool Abortable
	{
		get
		{
			return _linkLabelAbort.Visible;
		}
		set
		{
			_linkLabelAbort.Visible = value;
		}
	}

	public bool Aborting => _bAborting;

	[Browsable(true)]
	public ProgressBarStyle Style
	{
		get
		{
			return _progressBar.Style;
		}
		set
		{
			_progressBar.Style = value;
		}
	}

	[Browsable(true)]
	public event EventHandler Finished;

	public ProgressControl()
	{
		InitializeComponent();
	}

	private void _linkLabelAbort_LinkClicked(object sender, LinkLabelLinkClickedEventArgs e)
	{
		_bAborting = true;
	}

	public void Finish()
	{
		base.Visible = false;
		Label lblTask = _lblTask;
		string text = (_lblElement.Text = string.Empty);
		lblTask.Text = text;
		RaiseFinished();
	}

	public void NextTask(string stTask, int nItemsTotal, string stItemsUnit)
	{
		if (stTask == null)
		{
			throw new ArgumentNullException("stTask");
		}
		_lblTask.Text = stTask;
		if (_progressBar.Style != ProgressBarStyle.Marquee)
		{
			_progressBar.Maximum = nItemsTotal;
			_progressBar.Minimum = 0;
			_progressBar.Value = 0;
		}
		_stUnit = stItemsUnit;
		Update();
	}

	private void RaiseFinished()
	{
		if (this.Finished != null)
		{
			this.Finished(this, EventArgs.Empty);
		}
	}

	public void Reset()
	{
		_bAborting = false;
	}

	public void StartLengthyOperation()
	{
		base.Visible = true;
	}

	public void TaskProgress(string stItem)
	{
		TaskProgress(stItem, 1);
	}

	public void TaskProgress(string stItem, int nItemsCompletedIncrement)
	{
		string text = string.Empty;
		if (stItem != null && stItem.Length > 0)
		{
			text = stItem;
		}
		if (_progressBar.Style != ProgressBarStyle.Marquee)
		{
			text += $" ({_progressBar.Value + nItemsCompletedIncrement}/{_progressBar.Maximum}";
			if (_stUnit != null && _stUnit.Length > 0)
			{
				text += $" {_stUnit}";
			}
			text += ")";
		}
		_lblElement.Text = text;
		if (_progressBar.Style != ProgressBarStyle.Marquee && _progressBar.Minimum <= _progressBar.Value && _progressBar.Value < _progressBar.Maximum)
		{
			_progressBar.Value += nItemsCompletedIncrement;
		}
		Application.DoEvents();
	}

	protected override void Dispose(bool disposing)
	{
		if (disposing && components != null)
		{
			components.Dispose();
		}
		base.Dispose(disposing);
	}

	private void InitializeComponent()
	{
		this._lblTask = new System.Windows.Forms.Label();
		this._progressBar = new System.Windows.Forms.ProgressBar();
		this._linkLabelAbort = new System.Windows.Forms.LinkLabel();
		this._lblElement = new System.Windows.Forms.Label();
		base.SuspendLayout();
		System.ComponentModel.ComponentResourceManager componentResourceManager = new System.ComponentModel.ComponentResourceManager(typeof(Inovance.InoPro.InoControls.ProgressControl));
		componentResourceManager.ApplyResources(this._lblTask, "_lblTask");
		this._lblTask.Name = "_lblTask";
		componentResourceManager.ApplyResources(this._progressBar, "_progressBar");
		this._progressBar.Name = "_progressBar";
		componentResourceManager.ApplyResources(this._linkLabelAbort, "_linkLabelAbort");
		this._linkLabelAbort.Name = "_linkLabelAbort";
		this._linkLabelAbort.TabStop = true;
		this._linkLabelAbort.LinkClicked += new System.Windows.Forms.LinkLabelLinkClickedEventHandler(_linkLabelAbort_LinkClicked);
		componentResourceManager.ApplyResources(this._lblElement, "_lblElement");
		this._lblElement.Name = "_lblElement";
		base.Controls.Add(this._lblElement);
		base.Controls.Add(this._linkLabelAbort);
		base.Controls.Add(this._progressBar);
		base.Controls.Add(this._lblTask);
		base.Name = "ProgressControl";
		componentResourceManager.ApplyResources(this, "$this");
		base.ResumeLayout(false);
	}
}
